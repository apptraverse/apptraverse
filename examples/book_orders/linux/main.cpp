#include "../common/presentation.h"
#include "../common/session.h"

#include "apptraverse/ui/ui_constraint_layout.h"
#include <gtk/gtk.h>
#include <fcntl.h>
#include <sys/file.h>
#include <unistd.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <iostream>
#include <optional>
#include <utility>

namespace {
using namespace book_orders;
using namespace apptraverse::ui;
enum class Page { Orders, Team, Activity, Inbox };
constexpr std::array<std::string_view,9> keys{"customer","email","books","platform","amount",
                                            "currency","assignee","reference","notes"};
constexpr std::array<std::string_view,9> en{"Customer","Email","Book titles · one per line","Sales platform",
                                           "Amount","Currency","Assignee","Sales reference","Notes"};
constexpr std::array<std::string_view,9> ru{"Покупатель","Email","Книги · по одной на строку","Канал продаж",
                                           "Сумма","Валюта","Ответственный","Номер продажи","Примечания"};
constexpr char stylesheet[] = R"CSS(
  .orders { background: #f6f8fd; color: #1d2842; }
  .orders .headline { font-size: 27px; font-weight: 700; }
  .orders .section { font-size: 18px; font-weight: 700; }
  .orders .quiet { color: #566580; }
  .orders .editor { background-color: #fff; border: 1px solid #d5deed; border-radius: 12px; padding: 16px; }
  .orders button.primary { background: #354ed3; color: #fff; border-color: #354ed3; text-shadow: none; }
  .orders button.active { background: #e6edff; color: #263eaa; border-color: #aabbee; text-shadow: none; }
  .orders.dark { background: #161b2b; color: #eef3fe; }
  .orders.dark .quiet { color: #acbbd6; }
  .orders.dark .editor { background-color: #212a3e; border-color: #42506d; }
  .orders.dark button, .orders.dark combobox button, .orders.dark entry,
  .orders.dark treeview, .orders.dark textview, .orders.dark textview text {
    color: #eef3fe; background-color: #212a3e; background-image: none;
    border-color: #42506d; text-shadow: none; caret-color: #eef3fe;
  }
  .orders.dark treeview.view:selected, .orders.dark entry selection, .orders.dark textview text selection {
    color: #fff; background-color: #43578f;
  }
  .orders.dark treeview header button { color: #acbbd6; background-color: #191f32; }
  .orders.dark button:disabled, .orders.dark entry:disabled { color: #8896b0; }
  .orders.dark button.primary { background: #99aeff; color: #131a38; border-color: #99aeff; }
  .orders button.primary:disabled { color: #647491; background: #e4eaf8; border-color: #d5deed; }
  .orders.dark button.primary:disabled { color: #acbbd6; background: #283452; border-color: #42506d; }
  .orders.dark button.active { background: #323f65; color: #eef3fe; border-color: #7888b5; }
)CSS";

void Style(GtkWidget* widget,char const* name) {
  gtk_style_context_add_class(gtk_widget_get_style_context(widget),name);
}
void Pack(GtkWidget* box,GtkWidget* widget,bool grow=false) {
  gtk_box_pack_start(GTK_BOX(box),widget,grow,grow,0);
}
GtkWidget* Box(GtkOrientation axis=GTK_ORIENTATION_VERTICAL,int spacing=7) {
  return gtk_box_new(axis,spacing);
}
GtkWidget* Label(char const* style=nullptr) {
  auto* label=gtk_label_new(nullptr);
  gtk_label_set_xalign(GTK_LABEL(label),0.0F);
  gtk_label_set_ellipsize(GTK_LABEL(label),PANGO_ELLIPSIZE_END);
  if(style) Style(label,style);
  return label;
}
GtkWidget* Scroll(GtkWidget* child,int minHeight=0) {
  auto* box=gtk_scrolled_window_new(nullptr,nullptr);
  gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(box),GTK_POLICY_AUTOMATIC,GTK_POLICY_AUTOMATIC);
  gtk_scrolled_window_set_shadow_type(GTK_SCROLLED_WINDOW(box),GTK_SHADOW_IN);
  gtk_widget_set_size_request(box,-1,minHeight);
  gtk_container_add(GTK_CONTAINER(box),child);
  return box;
}
void Visibility(GtkWidget* widget,bool visible) { gtk_widget_set_visible(widget,visible); }
void Set(GtkWidget* widget,std::string const& text) {
  if(GTK_IS_LABEL(widget)) gtk_label_set_text(GTK_LABEL(widget),text.c_str());
  else if(GTK_IS_BUTTON(widget)) gtk_button_set_label(GTK_BUTTON(widget),text.c_str());
  else if(GTK_IS_ENTRY(widget)) {
    if(text!=gtk_entry_get_text(GTK_ENTRY(widget))) gtk_entry_set_text(GTK_ENTRY(widget),text.c_str());
  } else if(GTK_IS_TEXT_VIEW(widget)) {
    auto* buffer=gtk_text_view_get_buffer(GTK_TEXT_VIEW(widget));
    GtkTextIter first{},last{};
    gtk_text_buffer_get_bounds(buffer,&first,&last);
    auto old=gtk_text_buffer_get_text(buffer,&first,&last,FALSE);
    if(text!=old) gtk_text_buffer_set_text(buffer,text.c_str(),static_cast<gint>(text.size()));
    g_free(old);
  }
}
std::string Get(GtkWidget* widget) {
  if(GTK_IS_ENTRY(widget)) return gtk_entry_get_text(GTK_ENTRY(widget));
  auto* buffer=gtk_text_view_get_buffer(GTK_TEXT_VIEW(widget));
  GtkTextIter first{},last{};
  gtk_text_buffer_get_bounds(buffer,&first,&last);
  auto text=gtk_text_buffer_get_text(buffer,&first,&last,FALSE);
  std::string value=text;
  g_free(text);
  return value;
}
GtkWidget* Multi(bool input) {
  auto* widget=gtk_text_view_new();
  gtk_text_view_set_wrap_mode(GTK_TEXT_VIEW(widget),GTK_WRAP_WORD_CHAR);
  gtk_text_view_set_editable(GTK_TEXT_VIEW(widget),input);
  gtk_text_view_set_left_margin(GTK_TEXT_VIEW(widget),8);
  gtk_text_view_set_right_margin(GTK_TEXT_VIEW(widget),8);
  gtk_text_view_set_top_margin(GTK_TEXT_VIEW(widget),5);
  gtk_text_view_set_bottom_margin(GTK_TEXT_VIEW(widget),5);
  return widget;
}
struct Row {
  std::string id,customer,platform,status,amount,date;
  bool completed{};
  bool operator==(Row const&) const=default;
};

struct Window {
  GtkWidget *window{},*root{},*header{},*summary{},*footer{},*theme{},*language{},*search{},
      *filter{},*sort{},*add{},*panes{},*tree{},*heading{},*metadata{},*editor{},*editControls{},
      *save{},*cancel{},*toggle{},*remove{},*extra{},*extraTitle{},*extraText{},*workspace{},*inviteForm{},
      *endpoint{},*recipient{},*name{},*role{},*invite{},*token{},*joinText{},*join{},*demo{},
      *copyId{},*copyToken{},*readNotices{};
  GtkAdjustment* scroll{};
  GtkListStore* store{};
  GtkCssProvider* css{};
  std::array<GtkWidget*,4> tabs{};
  std::array<GtkWidget*,5> teamLabels{};
  std::array<GtkWidget*,9> labels{},fields{};
  std::array<GtkTreeViewColumn*,5> columns{};
  std::unique_ptr<Session> session;
  std::shared_ptr<Window*> wake=std::make_shared<Window*>(this);
  View view;
  Preferences prefs;
  std::vector<Row> rows;
  Order before;
  std::optional<Order> saving;
  std::string firstInvite;
  Page page{Page::Orders};
  bool restoring{}, restored{}, closing{}, positioned{};
  int locale{-1};
  guint checkpoint{},scrollRestore{};

  std::string T(std::string_view a,std::string_view b) const { return Translate(prefs.language,a,b); }
  void Text(GtkWidget* widget,std::string_view a,std::string_view b) const { Set(widget,T(a,b)); }

  static void Click(GtkWidget* widget,gpointer raw) { static_cast<Window*>(raw)->ActionFor(widget); }
  GtkWidget* Button(GtkWidget* box,bool primary=false) {
    auto* button=gtk_button_new();
    if(primary) Style(button,"primary");
    g_signal_connect(button,"clicked",G_CALLBACK(Click),this);
    Pack(box,button);
    return button;
  }
  static void Changed(GtkWidget*,gpointer raw) { static_cast<Window*>(raw)->Filters(); }
  static void DraftChanged(GObject*,gpointer raw) { static_cast<Window*>(raw)->Edit(); }
  static void Cursor(GObject*,GParamSpec*,gpointer raw) { static_cast<Window*>(raw)->Schedule(); }
  static void Marker(GtkTextBuffer*,GtkTextIter*,GtkTextMark*,gpointer raw) {
    static_cast<Window*>(raw)->Schedule();
  }
  static void Scrolled(GtkAdjustment*,gpointer raw) { static_cast<Window*>(raw)->Schedule(); }
  static void Allocate(GtkWidget* widget,GtkAllocation* bounds,gpointer raw) {
    auto& self=*static_cast<Window*>(raw);
    if(self.positioned || bounds->width<820) return;
    UiLayoutNode orders,detail,layout;
    orders.control_id=1; orders.min_width=480; orders.preferred_width=570; orders.grow=1;
    detail.control_id=2; detail.min_width=350; detail.preferred_width=390; detail.max_width=420;
    layout.flow=UiLayoutFlow::kHorizontal; layout.children={orders,detail};
    int leftWidth{},rightWidth{};
    auto* split=GTK_PANED(widget);
    gtk_widget_get_preferred_width(gtk_paned_get_child1(split),nullptr,&leftWidth);
    gtk_widget_get_preferred_width(gtk_paned_get_child2(split),nullptr,&rightWidth);
    auto result=ComputeUiConstraintLayout(layout,bounds->width,bounds->height,
        {{1,0,0,static_cast<double>(leftWidth),0},{2,0,0,static_cast<double>(rightWidth),0}});
    if(result.valid) {
      self.positioned=true;
      gtk_paned_set_position(split,static_cast<int>(result.controls.front().width));
    }
  }

  GtkWidget* FieldAt(int i) {
    auto* group=Box();
    labels[i]=Label("quiet");
    Pack(group,labels[i]);
    bool multi=i==2 || i==8;
    auto* widget=multi ? Multi(true) : gtk_entry_new();
    fields[i]=widget;
    gtk_label_set_mnemonic_widget(GTK_LABEL(labels[i]),widget);
    Pack(group,multi ? Scroll(widget,56) : widget);
    if(multi) {
      auto* buffer=gtk_text_view_get_buffer(GTK_TEXT_VIEW(widget));
      g_signal_connect(buffer,"changed",G_CALLBACK(DraftChanged),this);
      g_signal_connect(buffer,"mark-set",G_CALLBACK(Marker),this);
    } else {
      g_signal_connect(widget,"changed",G_CALLBACK(DraftChanged),this);
      g_signal_connect(widget,"notify::cursor-position",G_CALLBACK(Cursor),this);
      g_signal_connect(widget,"notify::selection-bound",G_CALLBACK(Cursor),this);
    }
    return group;
  }
  void Build() {
    window=gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_title(GTK_WINDOW(window),"Book Order Management");
    gtk_window_set_default_size(GTK_WINDOW(window),1210,820);
    gtk_widget_set_size_request(window,900,660);
    root=Box(GTK_ORIENTATION_VERTICAL,12);
    gtk_container_set_border_width(GTK_CONTAINER(root),22);
    Style(root,"orders");
    gtk_container_add(GTK_CONTAINER(window),root);
    auto* bar=Box(GTK_ORIENTATION_HORIZONTAL,9);
    header=Label("headline");
    Pack(bar,header,true);
    theme=Button(bar);
    language=Button(bar);
    Pack(root,bar);
    auto* nav=Box(GTK_ORIENTATION_HORIZONTAL,8);
    for(auto& tab:tabs) tab=Button(nav);
    Pack(root,nav);

    panes=gtk_paned_new(GTK_ORIENTATION_HORIZONTAL);
    auto* left=Box();
    gtk_widget_set_margin_end(left,16);
    gtk_paned_pack1(GTK_PANED(panes),left,TRUE,FALSE);
    auto* toolbar=Box(GTK_ORIENTATION_HORIZONTAL,7);
    summary=Label("section");
    Pack(left,summary);
    search=gtk_search_entry_new();
    Pack(toolbar,search,true);
    filter=gtk_combo_box_text_new();
    sort=gtk_combo_box_text_new();
    Pack(toolbar,filter); Pack(toolbar,sort);
    add=Button(toolbar,true);
    Pack(left,toolbar);
    for(auto* entry:{search,filter,sort}) g_signal_connect(entry,"changed",G_CALLBACK(Changed),this);
    g_signal_connect(search,"notify::cursor-position",G_CALLBACK(Cursor),this);
    g_signal_connect(search,"notify::selection-bound",G_CALLBACK(Cursor),this);

    store=gtk_list_store_new(7,G_TYPE_STRING,G_TYPE_STRING,G_TYPE_STRING,G_TYPE_STRING,
                             G_TYPE_STRING,G_TYPE_STRING,G_TYPE_STRING);
    tree=gtk_tree_view_new_with_model(GTK_TREE_MODEL(store));
    g_object_unref(store);
    gtk_tree_view_set_enable_search(GTK_TREE_VIEW(tree),FALSE);
    gtk_tree_view_set_headers_clickable(GTK_TREE_VIEW(tree),TRUE);
    gtk_tree_view_set_grid_lines(GTK_TREE_VIEW(tree),GTK_TREE_VIEW_GRID_LINES_HORIZONTAL);
    for(int i=0;i<5;++i) {
      auto* cell=gtk_cell_renderer_text_new();
      g_object_set(cell,"ypad",9,"xpad",8,"ellipsize",PANGO_ELLIPSIZE_END,nullptr);
      columns[i]=gtk_tree_view_column_new_with_attributes("",cell,"text",i,nullptr);
      if(i==2) gtk_tree_view_column_add_attribute(columns[i],cell,"foreground",6);
      constexpr std::array widths{150,108,113,105,175};
      gtk_tree_view_column_set_expand(columns[i],i==0);
      gtk_tree_view_column_set_min_width(columns[i],widths[i]);
      gtk_tree_view_column_set_resizable(columns[i],TRUE);
      gtk_tree_view_append_column(GTK_TREE_VIEW(tree),columns[i]);
      if(i==0 || i==3 || i==4) g_signal_connect(columns[i],"clicked",G_CALLBACK(+[](GtkTreeViewColumn* c,gpointer raw) {
        auto& self=*static_cast<Window*>(raw);
        self.prefs.sort=c==self.columns[0]?Sort::Customer:c==self.columns[3]?Sort::Amount:
            (self.prefs.sort==Sort::Newest?Sort::Oldest:Sort::Newest);
        gtk_combo_box_set_active(GTK_COMBO_BOX(self.sort),static_cast<int>(self.prefs.sort));
      }),this);
    }
    g_signal_connect(gtk_tree_view_get_selection(GTK_TREE_VIEW(tree)),"changed",G_CALLBACK(+[](
        GtkTreeSelection* selection,gpointer raw) { static_cast<Window*>(raw)->Select(selection); }),this);
    auto* orderScroll=Scroll(tree);
    scroll=gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(orderScroll));
    g_signal_connect(scroll,"value-changed",G_CALLBACK(Scrolled),this);
    Pack(left,orderScroll,true);

    editor=Box();
    Style(editor,"editor");
    heading=Label("section"); metadata=Label("quiet");
    Pack(editor,heading); Pack(editor,metadata);
    editControls=Box();
    Pack(editor,editControls);
    for(int i:{0,1,2,3}) Pack(editControls,FieldAt(i));
    for(int i:{4,6}) {
      auto* line=Box(GTK_ORIENTATION_HORIZONTAL,8);
      Pack(line,FieldAt(i),true); Pack(line,FieldAt(i+1),true);
      Pack(editControls,line);
    }
    Pack(editControls,FieldAt(8));
    auto* actions=Box(GTK_ORIENTATION_HORIZONTAL,7);
    save=Button(actions,true); cancel=Button(actions);
    Pack(editControls,actions);
    auto* orderActions=Box(GTK_ORIENTATION_HORIZONTAL,7);
    toggle=Button(orderActions); remove=Button(orderActions);
    Pack(editControls,orderActions);
    gtk_widget_set_size_request(editor,330,-1);
    gtk_paned_pack2(GTK_PANED(panes),editor,FALSE,FALSE);
    g_signal_connect(panes,"size-allocate",G_CALLBACK(Allocate),this);
    Pack(root,panes,true);

    extra=Box();
    extraTitle=Label("section");
    Pack(extra,extraTitle);
    auto* body=Box(GTK_ORIENTATION_HORIZONTAL,18);
    extraText=Multi(false);
    Pack(body,Scroll(extraText,130),true);
    workspace=Box();
    gtk_widget_set_size_request(workspace,360,-1);
    auto entry=[&](GtkWidget* parent,int label,bool editable) {
      teamLabels[label]=Label("quiet");
      Pack(parent,teamLabels[label]);
      auto* input=gtk_entry_new();
      gtk_editable_set_editable(GTK_EDITABLE(input),editable);
      gtk_label_set_mnemonic_widget(GTK_LABEL(teamLabels[label]),input);
      Pack(parent,input);
      return input;
    };
    endpoint=entry(workspace,0,false); copyId=Button(workspace);
    inviteForm=Box();
    recipient=entry(inviteForm,1,true); name=entry(inviteForm,2,true);
    role=gtk_combo_box_text_new();
    auto* roleLine=Box(GTK_ORIENTATION_HORIZONTAL,8);
    Pack(roleLine,role,true); invite=Button(roleLine,true); Pack(inviteForm,roleLine);
    token=entry(inviteForm,3,false); copyToken=Button(inviteForm);
    Pack(workspace,inviteForm);
    demo=Button(workspace);
    joinText=entry(workspace,4,true); join=Button(workspace,true);
    Pack(body,workspace);
    Pack(extra,body,true);
    auto* bottom=Box(GTK_ORIENTATION_HORIZONTAL,7);
    readNotices=Button(bottom); Pack(extra,bottom);
    Pack(root,extra,true);
    footer=Label("quiet");
    Pack(root,footer);
    css=gtk_css_provider_new();
    gtk_css_provider_load_from_data(css,stylesheet,-1,nullptr);
    gtk_style_context_add_provider_for_screen(gtk_widget_get_screen(window),GTK_STYLE_PROVIDER(css),
                                               GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
    g_signal_connect(window,"delete-event",G_CALLBACK(+[](GtkWidget*,GdkEvent*,gpointer raw)->gboolean {
      auto& self=*static_cast<Window*>(raw);
      self.Persist(); self.closing=true; *self.wake=nullptr;
      if(self.session) self.session->Stop();
      return FALSE;
    }),this);
    g_signal_connect(window,"destroy",G_CALLBACK(gtk_main_quit),nullptr);
  }

  void Choices(GtkWidget* widget,std::initializer_list<std::string> values,int current) {
    auto* text=GTK_COMBO_BOX_TEXT(widget);
    gtk_combo_box_text_remove_all(text);
    for(auto const& value:values) gtk_combo_box_text_append_text(text,value.c_str());
    gtk_combo_box_set_active(GTK_COMBO_BOX(widget),current);
  }
  void Localize() {
    if(locale==static_cast<int>(prefs.language)) return;
    locale=static_cast<int>(prefs.language);
    Text(header,"Book orders","Книжные заказы");
    Text(tabs[0],"Orders","Заказы"); Text(tabs[1],"Workspace","Команда"); Text(tabs[2],"Activity","История");
    Text(add,"+ New order","+ Новый заказ"); Text(save,"Save order","Сохранить");
    Text(cancel,"Cancel","Отмена"); Text(remove,"Delete","Удалить");
    Text(teamLabels[0],"Your Æthernet ID","Ваш Æthernet ID"); Text(copyId,"Copy ID","Копировать ID");
    Text(teamLabels[1],"Recipient's Æthernet ID","Æthernet ID участника");
    Text(teamLabels[2],"Participant's name","Имя участника"); Text(invite,"Issue invitation","Создать приглашение");
    Text(teamLabels[3],"Invitation to share","Код приглашения"); Text(copyToken,"Copy invitation","Копировать код");
    Text(teamLabels[4],"Invitation from another workspace","Код из другой команды");
    Text(join,"Join workspace","Присоединиться"); Text(demo,"Load 30 demo orders","Загрузить 30 примеров");
    Text(readNotices,"Mark all as read","Отметить прочитанными");
    gtk_entry_set_placeholder_text(GTK_ENTRY(search),T("Search orders","Поиск по заказам").c_str());
    for(int i=0;i<static_cast<int>(keys.size());++i) Text(labels[i],en[i],ru[i]);
    Choices(filter,{T("All statuses","Все статусы"),T("Pending","В работе"),T("Completed","Завершён")},
            static_cast<int>(prefs.filter));
    Choices(sort,{T("Newest first","Сначала новые"),T("Oldest first","Сначала старые"),T("Customer","Покупатель"),
            T("Amount","Сумма")},static_cast<int>(prefs.sort));
    Choices(role,{T("Employee","Сотрудник"),T("Manager","Менеджер")},
            std::max(0,gtk_combo_box_get_active(GTK_COMBO_BOX(role))));
    const std::array titles{T("Customer","Покупатель"),T("Platform","Канал"),T("Status","Статус"),
                            T("Amount","Сумма"),T("Created","Создан")};
    for(int i=0;i<static_cast<int>(titles.size());++i) gtk_tree_view_column_set_title(columns[i],titles[i].c_str());
  }

  void Highlight() {
    auto* selection=gtk_tree_view_get_selection(GTK_TREE_VIEW(tree));
    gtk_tree_selection_unselect_all(selection);
    auto it=std::find_if(rows.begin(),rows.end(),[&](auto const& row) { return row.id==prefs.selected; });
    if(it==rows.end()) return;
    auto* path=gtk_tree_path_new_from_indices(static_cast<int>(it-rows.begin()),-1);
    gtk_tree_selection_select_path(selection,path);
    gtk_tree_path_free(path);
  }
  void RestoreScroll() {
    if(scrollRestore) g_source_remove(scrollRestore);
    auto value=static_cast<double>(prefs.scroll);
    scrollRestore=g_idle_add_full(G_PRIORITY_DEFAULT_IDLE,+[](gpointer raw)->gboolean {
      auto& self=*static_cast<Window*>(raw);
      self.scrollRestore=0;
      if(self.page==Page::Orders && !self.closing) {
        self.restoring=true;
        gtk_adjustment_set_value(self.scroll,self.prefs.scroll);
        self.restoring=false;
      }
      return G_SOURCE_REMOVE;
    },this,nullptr);
    gtk_adjustment_set_value(scroll,value);
  }
  void Rebuild() {
    view.preferences=prefs;
    std::vector<Row> next;
    for(auto order:VisibleOrders(view)) {
      next.push_back({order->id,order->customer,order->platform,
          order->completed?T("Completed","Завершён"):T("Pending","В работе"),
          FormatAmount(order->amountMinor)+" "+order->currency,FormatDate(order->createdAt),order->completed});
    }
    if(next==rows) return;
    rows=std::move(next);
    gtk_list_store_clear(store);
    bool useDark=prefs.theme==Theme::Dark;
    for(auto const& row:rows) {
      auto shade=row.completed?(useDark?"#6fdea8":"#11704d"):(useDark?"#eeba6c":"#87510e");
      GtkTreeIter iter{};
      gtk_list_store_insert_with_values(store,&iter,-1,0,row.customer.c_str(),1,row.platform.c_str(),
          2,row.status.c_str(),3,row.amount.c_str(),4,row.date.c_str(),5,row.id.c_str(),6,shade,-1);
    }
    Highlight();
    RestoreScroll();
  }
  Order const* Selected() const {
    auto it=std::find_if(view.orders.begin(),view.orders.end(),[&](auto const& order){return order.id==prefs.selected;});
    return it==view.orders.end()?nullptr:&*it;
  }
  void Fill(Order const& order) {
    std::array values{order.customer,order.email,JoinBooks(order.books),order.platform,
        (order.amountMinor || !order.id.empty()) ? FormatAmount(order.amountMinor):std::string{},
        order.currency,order.assignee,order.reference,order.notes};
    for(int i=0;i<static_cast<int>(values.size());++i) Set(fields[i],values[i]);
  }
  bool Draft(Order& data) {
    data.customer=Get(fields[0]); data.email=Get(fields[1]); data.books=SplitBooks(Get(fields[2]));
    data.platform=Get(fields[3]);
    bool valid=ParseAmount(Get(fields[4]),data.amountMinor);
    data.currency=Get(fields[5]); data.assignee=Get(fields[6]);
    if(view.version>=2) data.reference=Get(fields[7]);
    data.notes=Get(fields[8]);
    return valid;
  }
  void Enable(GtkWidget* widget,bool active) { gtk_widget_set_sensitive(widget,active); }
  void PaintOrders() {
    Rebuild();
    auto waiting=std::count_if(view.orders.begin(),view.orders.end(),[](auto const& order){return !order.completed;});
    Set(summary,std::to_string(view.orders.size())+T(" orders    ·    "," заказов    ·    ")+
        std::to_string(waiting)+T(" pending    ·    "," в работе    ·    ")+
        std::to_string(view.orders.size()-waiting)+T(" completed"," завершено"));
    auto order=Selected();
    if(prefs.editing && prefs.selected.empty()) Text(heading,"New order","Новый заказ");
    else if(order) Text(heading,"Order details","Данные заказа");
    else Text(heading,"Select an order","Выберите заказ");
    Visibility(editControls,prefs.editing || order);
    Enable(add,view.ready);
    if(order && !prefs.editing) { Fill(*order); before=*order; }
    std::string stamp;
    if(order) stamp=(order->completed?T("Completed ","Завершён "):"")+
        FormatDate(order->completed?order->completedAt:order->createdAt)+"  ·  "+order->lastAuthor;
    Set(metadata,stamp);
    bool done=order && order->completed;
    Text(toggle,done?"Reopen order":"Mark completed",done?"Вернуть в работу":"Завершить заказ");
    Enable(toggle,order && view.ready);
    Enable(remove,order && view.ready && view.role==Role::Manager);
    Enable(save,prefs.editing && !saving && view.ready && (prefs.selected.empty() || order));
    Enable(cancel,prefs.editing);
    Enable(fields[7],view.version>=2);
  }
  void PaintExtra(bool unread) {
    std::string content;
    Visibility(workspace,page==Page::Team);
    Visibility(readNotices,page==Page::Inbox);
    if(page==Page::Team) {
      Text(extraTitle,"Workspace members","Участники команды");
      for(auto const& member:view.members) {
        content+=member.name+"  ·  "+(member.role==Role::Manager?T("Manager","Менеджер"):T("Employee","Сотрудник"))+
            "\n"+member.endpoint+"\n\n";
      }
      if(content.empty()) content=T("No confirmed participants yet.","Подтверждённых участников пока нет.");
      Set(endpoint,view.endpoint); Set(token,view.invite);
      Visibility(inviteForm,view.canInvite);
      Visibility(demo,view.role==Role::Manager);
      Enable(copyId,!view.endpoint.empty()); Enable(copyToken,!view.invite.empty());
      Enable(invite,view.canInvite && !view.endpoint.empty());
      Enable(demo,view.orders.empty() && view.role==Role::Manager);
      Enable(join,view.ready);
    } else if(page==Page::Activity) {
      Text(extraTitle,"Order activity","История заказов");
      std::array states{T("Created","Создан"),T("Edited","Изменён"),T("Completed","Завершён"),
          T("Reopened","Возвращён в работу"),T("Deleted","Удалён"),T("Invited","Приглашён")};
      for(auto const& item:view.history) content+=states[static_cast<int>(item.change)]+"  ·  "+
          item.author+"  ·  "+FormatDate(item.time)+"\n"+item.detail+"\n"+item.orderId+"\n\n";
      if(content.empty()) content=T("No activity yet.","История пока пуста.");
    } else {
      Text(extraTitle,"Completion notifications","Уведомления о завершении");
      for(auto const& item:view.notices) content+=(item.read?"":"●  ")+item.customer+"  ·  "+item.author+
          "  ·  "+FormatDate(item.time)+"\n"+item.orderId+"\n\n";
      if(content.empty()) content=T("No notifications yet.","Уведомлений пока нет.");
      Enable(readNotices,unread);
    }
    Set(extraText,content);
  }
  void Render() {
    restoring=true;
    Localize();
    Visibility(panes,page==Page::Orders);
    Visibility(extra,page!=Page::Orders);
    auto unread=std::count_if(view.notices.begin(),view.notices.end(),[](auto const& n){return !n.read;});
    Set(tabs[3],T("Inbox","Уведомления")+(unread?"  "+std::to_string(unread):""));
    for(int i=0;i<static_cast<int>(tabs.size());++i) {
      auto* context=gtk_widget_get_style_context(tabs[i]);
      if(i==static_cast<int>(page)) gtk_style_context_add_class(context,"active");
      else gtk_style_context_remove_class(context,"active");
    }
    auto* settings=gtk_widget_get_settings(root);
    auto context=gtk_widget_get_style_context(root);
    gboolean preferDark=prefs.theme==Theme::Dark;
    if(preferDark) gtk_style_context_add_class(context,"dark");
    else gtk_style_context_remove_class(context,"dark");
    g_object_set(settings,"gtk-application-prefer-dark-theme",preferDark,nullptr);
    Text(theme,preferDark?"Light theme":"Dark theme",preferDark?"Светлая тема":"Тёмная тема");
    Set(language,prefs.language==Language::English?"Русский":"English");
    auto status=!view.ready?T("Opening workspace…","Открытие рабочего пространства…"):
        view.online?T("Æthernet connected","Æthernet подключён"):
        T("Offline · changes saved locally","Без сети · изменения сохраняются локально");
    if(!view.status.empty()) status+="    ·    "+StatusText(view.preferences.language,view.status);
    Set(footer,status);
    if(page==Page::Orders) PaintOrders(); else PaintExtra(unread!=0);
    restoring=false;
  }

  void RememberFocus() {
    auto* focus=gtk_window_get_focus(GTK_WINDOW(window));
    auto entry=std::find(fields.begin(),fields.end(),focus);
    if(focus!=search && entry==fields.end()) return;
    prefs.field=focus==search?"search":std::string(keys[entry-fields.begin()]);
    if(GTK_IS_EDITABLE(focus)) {
      if(!gtk_editable_get_selection_bounds(GTK_EDITABLE(focus),&prefs.selectionStart,&prefs.selectionEnd)) {
        prefs.selectionStart=prefs.selectionEnd=gtk_editable_get_position(GTK_EDITABLE(focus));
      }
    } else {
      auto buffer=gtk_text_view_get_buffer(GTK_TEXT_VIEW(focus));
      GtkTextIter first{},last{};
      if(!gtk_text_buffer_get_selection_bounds(buffer,&first,&last)) {
        gtk_text_buffer_get_iter_at_mark(buffer,&first,gtk_text_buffer_get_insert(buffer));
        last=first;
      }
      prefs.selectionStart=gtk_text_iter_get_offset(&first);
      prefs.selectionEnd=gtk_text_iter_get_offset(&last);
    }
  }
  void RestoreFocus() {
    auto index=std::find(keys.begin(),keys.end(),prefs.field);
    auto* target=prefs.field=="search"?search:index!=keys.end()?fields[index-keys.begin()]:nullptr;
    if(!target || !gtk_widget_is_visible(target)) return;
    gtk_widget_grab_focus(target);
    if(GTK_IS_EDITABLE(target)) {
      gtk_editable_select_region(GTK_EDITABLE(target),prefs.selectionStart,prefs.selectionEnd);
    } else {
      auto* buffer=gtk_text_view_get_buffer(GTK_TEXT_VIEW(target));
      GtkTextIter first{},last{};
      auto count=gtk_text_buffer_get_char_count(buffer);
      gtk_text_buffer_get_iter_at_offset(buffer,&first,std::clamp(prefs.selectionStart,0,count));
      gtk_text_buffer_get_iter_at_offset(buffer,&last,std::clamp(prefs.selectionEnd,0,count));
      gtk_text_buffer_select_range(buffer,&last,&first);
      gtk_text_view_scroll_mark_onscreen(GTK_TEXT_VIEW(target),gtk_text_buffer_get_insert(buffer));
    }
  }
  void Persist() {
    if(checkpoint) { g_source_remove(checkpoint); checkpoint=0; }
    if(!restored || !session) return;
    if(page==Page::Orders) {
      if(!scrollRestore) prefs.scroll=static_cast<int>(std::round(gtk_adjustment_get_value(scroll)));
      RememberFocus();
      if(prefs.editing) Draft(prefs.draft);
    }
    session->SavePreferences(prefs);
  }
  void Schedule() {
    if(restoring || !restored || closing || page!=Page::Orders) return;
    if(checkpoint) g_source_remove(checkpoint);
    checkpoint=g_timeout_add(100,+[](gpointer raw)->gboolean {
      auto& self=*static_cast<Window*>(raw);
      self.checkpoint=0;
      self.Persist();
      return G_SOURCE_REMOVE;
    },this);
  }
  void Publish() {
    if(!session || closing) return;
    auto oldStatus=std::move(view.status);
    view=session->GetView();
    bool first=view.ready && !restored;
    if(first) {
      restored=true;
      prefs=view.preferences;
      restoring=true; locale=-1;
      Set(search,prefs.search);
      if(prefs.editing) {
        if(auto order=Selected()) before=*order;
        Fill(prefs.draft);
      }
      restoring=false;
    }
    if(saving && !view.preferences.editing && !view.preferences.selected.empty()) {
      prefs.selected=view.preferences.selected;
      prefs.editing=false; prefs.draft={}; saving.reset();
    } else if(saving && oldStatus!=view.status && !view.status.empty()) {
      saving.reset();
    }
    if(view.ready && !firstInvite.empty()) session->Submit({.action=Action::Join,.invite=std::exchange(firstInvite,{})});
    Render();
    if(first) {
      restoring=true; RestoreScroll(); RestoreFocus(); restoring=false;
    }
  }

  bool Alert(std::string const& text,bool question=false) {
    auto* dialog=gtk_message_dialog_new(GTK_WINDOW(window),GTK_DIALOG_MODAL,
        question?GTK_MESSAGE_QUESTION:GTK_MESSAGE_WARNING,question?GTK_BUTTONS_YES_NO:GTK_BUTTONS_CLOSE,
        "%s",text.c_str());
    if(question) gtk_dialog_set_default_response(GTK_DIALOG(dialog),GTK_RESPONSE_NO);
    bool accepted=gtk_dialog_run(GTK_DIALOG(dialog))==GTK_RESPONSE_YES;
    gtk_widget_destroy(dialog);
    return accepted;
  }
  bool Discard() {
    return !prefs.editing || Alert(T("Discard unsaved order changes?","Отменить несохранённые правки?"),true);
  }
  void Select(GtkTreeSelection* selection) {
    if(restoring || closing) return;
    GtkTreeIter entry{};
    GtkTreeModel* model{};
    if(!gtk_tree_selection_get_selected(selection,&model,&entry)) return;
    char* value{};
    gtk_tree_model_get(model,&entry,5,&value,-1);
    std::string id=value?value:"";
    g_free(value);
    if(id==prefs.selected || id.empty()) return;
    if(!Discard()) {
      restoring=true; Highlight(); restoring=false;
      return;
    }
    prefs.selected=std::move(id); prefs.editing=false; prefs.draft={}; prefs.field.clear(); saving.reset();
    Render(); Persist();
  }
  void Filters() {
    if(restoring || !session || closing) return;
    prefs.search=Get(search);
    prefs.filter=static_cast<Filter>(std::max(0,gtk_combo_box_get_active(GTK_COMBO_BOX(filter))));
    prefs.sort=static_cast<Sort>(std::max(0,gtk_combo_box_get_active(GTK_COMBO_BOX(sort))));
    prefs.scroll=0;
    Render(); Schedule();
  }
  void Edit() {
    if(restoring || closing || !session) return;
    if(!prefs.editing) {
      auto order=Selected();
      if(!order) return;
      before=*order; prefs.draft=*order; prefs.editing=true;
      Enable(save,true); Enable(cancel,true);
    }
    Schedule();
  }
  void Fresh() {
    if(!Discard()) return;
    before={}; prefs.selected.clear(); prefs.editing=true; prefs.draft={.currency="USD"}; saving.reset();
    restoring=true; Highlight(); Fill(prefs.draft); restoring=false;
    Render(); gtk_widget_grab_focus(fields[0]); Persist();
  }
  void SaveOrder() {
    auto draft=prefs.draft;
    if(!Draft(draft)) {
      Alert(T("Enter an amount such as 29.95.","Укажите сумму, например 29,95."));
      gtk_widget_grab_focus(fields[4]);
      return;
    }
    if(draft.customer.empty() || draft.email.empty() || draft.books.empty() ||
       draft.platform.empty() || draft.currency.empty()) {
      Alert(T("Enter the customer, email, titles, platform and currency.",
              "Заполните покупателя, email, названия, канал продаж и валюту."));
      return;
    }
    Persist();
    saving=draft;
    Enable(save,false);
    session->Submit({.action=prefs.selected.empty()?Action::Create:Action::Edit,
                     .order=std::move(draft),.before=before,.id=prefs.selected});
  }
  void ActionFor(GtkWidget* widget) {
    if(!session || closing) return;
    auto tab=std::find(tabs.begin(),tabs.end(),widget);
    if(tab!=tabs.end()) {
      Persist(); page=static_cast<Page>(tab-tabs.begin()); Render();
      if(page==Page::Orders) RestoreScroll();
    } else if(widget==theme) {
      prefs.theme=prefs.theme==Theme::Dark?Theme::Light:Theme::Dark;
      rows.clear();
      restoring=true;
      gtk_list_store_clear(store);
      restoring=false;
      Render(); Persist();
    } else if(widget==language) {
      prefs.language=prefs.language==Language::English?Language::Russian:Language::English;
      Render(); Persist();
    } else if(widget==add) Fresh();
    else if(widget==save) SaveOrder();
    else if(widget==cancel) { prefs.editing=false; prefs.draft={}; saving.reset(); Render(); Persist(); }
    else if(widget==toggle) {
      if(auto order=Selected()) session->Submit({.action=Action::SetCompleted,.id=order->id,
                                               .completed=!order->completed});
    } else if(widget==remove) {
      if(auto order=Selected();order && Alert(T("Delete the selected order?","Удалить выбранный заказ?"),true)) {
        session->Submit({.action=Action::Delete,.id=order->id});
        prefs.selected.clear(); prefs.editing=false; prefs.draft={}; saving.reset();
        restoring=true; Highlight(); restoring=false;
        Render(); Persist();
      }
    } else if(widget==copyId || widget==copyToken) {
      auto value=Get(widget==copyId?endpoint:token);
      gtk_clipboard_set_text(gtk_clipboard_get(GDK_SELECTION_CLIPBOARD),value.c_str(),-1);
    } else if(widget==invite) session->Submit({.action=Action::Invite,.endpoint=Get(recipient),.name=Get(name),
          .role=static_cast<Role>(gtk_combo_box_get_active(GTK_COMBO_BOX(role)))});
    else if(widget==join) session->Submit({.action=Action::Join,.invite=Get(joinText)});
    else if(widget==demo) session->Submit({.action=Action::LoadDemo});
    else if(widget==readNotices) {
      for(auto const& notice:view.notices) if(!notice.read) session->Submit({.action=Action::ReadNotice,.id=notice.id});
    }
  }
  void Run(Options options,std::string invitation) {
    prefs.language=options.language;
    firstInvite=std::move(invitation);
    Build();
    session=std::make_unique<Session>(std::move(options),[target=wake] {
      g_idle_add_full(G_PRIORITY_DEFAULT,+[](gpointer raw)->gboolean {
        auto targetFromMain=*static_cast<std::shared_ptr<Window*>*>(raw);
        if(*targetFromMain) (*targetFromMain)->Publish();
        return G_SOURCE_REMOVE;
      },new std::shared_ptr<Window*>(target),+[](gpointer raw) {
        delete static_cast<std::shared_ptr<Window*>*>(raw);
      });
    });
    gtk_widget_show_all(root);
    Publish();
    gtk_widget_show(window);
    gtk_main();
    *wake=nullptr;
    if(scrollRestore) g_source_remove(scrollRestore);
    if(checkpoint) g_source_remove(checkpoint);
    session.reset();
    g_object_unref(css);
  }
};

struct Startup { Options options; std::string invite; };
std::optional<Startup> Parse(int count,char** values) {
  Startup result;
  auto languages=g_get_language_names();
  if(languages && languages[0] && std::string_view(languages[0]).starts_with("ru")) {
    result.options.language=Language::Russian;
  }
  for(int i=1;i<count;++i) {
    std::string_view arg=values[i];
    if(arg=="--offline") result.options.network=false;
    else if(arg=="--profile" && i+1<count) result.options.profile=values[++i];
    else if(arg=="--name" && i+1<count) result.options.name=values[++i];
    else if(arg=="--join" && i+1<count) result.invite=values[++i];
    else if(arg=="--lang" && i+1<count) {
      std::string_view value=values[++i];
      if(value!="ru" && value!="en") return std::nullopt;
      result.options.language=value=="ru"?Language::Russian:Language::English;
    } else if(arg=="--version" && i+1<count) {
      std::string_view value=values[++i];
      if(value!="1" && value!="2") return std::nullopt;
      result.options.version=value=="1"?1:2;
    } else return std::nullopt;
  }
  if(result.options.profile.empty()) {
    result.options.profile=std::filesystem::path(g_get_user_data_dir())/"AppTraverse"/"BookOrders";
  }
  std::error_code error;
  result.options.profile=std::filesystem::absolute(result.options.profile,error).lexically_normal();
  if(error) return std::nullopt;
  return result;
}
}  // namespace

int main(int argc,char** argv) {
  auto startup=Parse(argc,argv);
  if(!startup) {
    std::cerr<<"book_orders [--profile PATH] [--name NAME] [--offline] [--lang en|ru] "
        "[--join INVITATION] [--version 1|2]\n";
    return EXIT_FAILURE;
  }
  g_set_prgname("book-orders");
  g_set_application_name("Book Order Management");
  if(!gtk_init_check(nullptr,nullptr)) {
    std::cerr<<"Book Order Management requires a GTK display.\n";
    return EXIT_FAILURE;
  }
  std::error_code error;
  std::filesystem::create_directories(startup->options.profile,error);
  auto lockPath=startup->options.profile/"desktop.lock";
  auto lock=error?-1:open(lockPath.c_str(),O_CREAT|O_RDWR|O_CLOEXEC,0600);
  if(lock<0 || flock(lock,LOCK_EX|LOCK_NB)!=0) {
    if(lock>=0) close(lock);
    std::cerr<<"The profile is already in use or could not be opened.\n";
    return EXIT_FAILURE;
  }
  Window{}.Run(std::move(startup->options),std::move(startup->invite));
  close(lock);
  return EXIT_SUCCESS;
}

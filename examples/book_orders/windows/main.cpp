#ifndef NOMINMAX
#define NOMINMAX
#endif

#include "../common/presentation.h"
#include "../common/session.h"

#include "apptraverse/platform/windows/win_ui_environment.h"
#include "apptraverse/platform/windows/win_ui_utf8.h"
#include "apptraverse/ui/ui_constraint_layout.h"

#include <commctrl.h>
#include <shellapi.h>
#include <shlobj.h>
#include <array>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <optional>
#include <utility>

#ifdef _MSC_VER
#pragma comment(linker, "/manifestdependency:\"type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")
#endif

namespace {
using namespace book_orders;
using namespace apptraverse::ui;
using namespace apptraverse::ui::windows;
constexpr UINT published = WM_APP + 1;
constexpr UINT selectRow = WM_APP + 2;
constexpr UINT restoreFocus = WM_APP + 3;
constexpr UINT_PTR checkpoint = 1;
constexpr wchar_t windowClass[] = L"AppTraverse.BookOrders";
constexpr wchar_t caption[] = L"Book Order Management";
enum Id {
  Title = 100, Orders, Team, History, Inbox, ThemeButton, LanguageButton,
  Summary, Search, FilterBox, SortBox, Add, Table, Heading, Metadata, Save, Cancel,
  Toggle, Remove, Footer, ExtraHeading, Extra, EndpointLabel, Endpoint, CopyEndpoint,
  RecipientLabel, Recipient, NameLabel, Name, RoleBox, Invite, TokenLabel,
  Token, CopyToken, JoinLabel, JoinToken, Join, Demo, ReadNotices,
  Label = 200, Field = 220
};
enum class Page { Orders, Team, History, Inbox };
struct Palette {
  COLORREF background, surface, text, muted, border, accent, onAccent, selected, green, amber, danger;
};
constexpr Palette light{RGB(246,248,253), RGB(255,255,255), RGB(29,40,66),
    RGB(86,101,128), RGB(213,222,237), RGB(53,78,211), RGB(255,255,255),
    RGB(230,237,255), RGB(17,112,77), RGB(135,81,14), RGB(169,52,53)};
constexpr Palette dark{RGB(22,27,43), RGB(33,42,62), RGB(238,243,254),
    RGB(172,187,214), RGB(66,80,109), RGB(153,174,255), RGB(19,26,56),
    RGB(50,63,101), RGB(111,222,168), RGB(238,186,108), RGB(255,154,157)};
constexpr std::array<std::string_view, 9> keys{"customer", "email", "books", "platform",
    "amount", "currency", "assignee", "reference", "notes"};
constexpr std::array<std::string_view, 9> en{"Customer", "Email", "Book titles · one per line",
    "Sales platform", "Amount", "Currency", "Assignee", "Sales reference", "Notes"};
constexpr std::array<std::string_view, 9> ru{"Покупатель", "Email", "Книги · по одной на строку",
    "Канал продаж", "Сумма", "Валюта", "Ответственный", "Номер продажи", "Примечания"};

void Write(HWND control, std::wstring const& value) { SetWindowTextW(control, value.c_str()); }

std::wstring ReadWide(HWND control) {
  auto length = GetWindowTextLengthW(control);
  std::wstring value(static_cast<std::size_t>(length) + 1, L'\0');
  value.resize(GetWindowTextW(control, value.data(), length + 1));
  return value;
}
std::string Read(HWND control) { return WideToUtf8(ReadWide(control)); }

std::wstring Lines(std::string_view value) {
  std::wstring result;
  for (auto ch : Utf8ToWide(value)) {
    if (ch == L'\n' && (result.empty() || result.back() != L'\r')) result += L'\r';
    result += ch;
  }
  return result;
}

bool Copy(HWND window, std::wstring const& value) {
  if (value.empty() || !OpenClipboard(window)) return false;
  auto size = (value.size() + 1) * sizeof(wchar_t);
  auto buffer = GlobalAlloc(GMEM_MOVEABLE, size);
  auto data = buffer ? GlobalLock(buffer) : nullptr;
  if (data) {
    std::memcpy(data, value.c_str(), size);
    GlobalUnlock(buffer);
  }
  auto copied = data && EmptyClipboard() && SetClipboardData(CF_UNICODETEXT, buffer);
  if (buffer && !copied) GlobalFree(buffer);
  CloseClipboard();
  return copied;
}

UiLayoutNode Leaf(int id, double width = 0, double height = 26, double grow = 0) {
  UiLayoutNode node;
  node.control_id = id;
  node.preferred_width = width;
  node.min_height = height;
  node.preferred_height = height;
  node.grow = grow;
  return node;
}
UiLayoutNode Row(std::vector<UiLayoutNode> children, double gap = 8, double grow = 0) {
  UiLayoutNode node;
  node.flow = UiLayoutFlow::kHorizontal;
  node.children = std::move(children);
  node.grow = grow;
  node.gap = gap;
  node.alignment = UiLayoutAlignment::kCenter;
  return node;
}
UiLayoutNode Column(std::vector<UiLayoutNode> children, double gap = 6, double grow = 0) {
  auto node = Row(std::move(children), gap, grow);
  node.flow = UiLayoutFlow::kVertical;
  node.alignment = UiLayoutAlignment::kStretch;
  return node;
}
UiLayoutNode Input(int label, int entry, int height = 28) {
  return Column({Leaf(label,0,17), Leaf(entry,0,height)}, 2, 1);
}

struct RowData {
  std::string id;
  std::array<std::wstring, 5> cells;
  bool completed{};
  bool operator==(RowData const&) const = default;
};

struct Window {
  HWND hwnd{};
  std::array<HWND, 240> controls{};
  std::unique_ptr<WinUiEnvironment> environment;
  std::unique_ptr<Session> session;
  HFONT regular{}, title{}, heading{};
  HBRUSH canvas{}, paper{};
  HIMAGELIST rowImages{};
  Palette color{light};
  View view;
  Preferences prefs;
  std::vector<RowData> rows;
  Page page{Page::Orders};
  Order before;
  std::optional<Order> saving;
  std::string firstInvite;
  bool restoring{}, restored{}, closing{}, layoutFailed{}, focusPending{};
  std::wstring layoutError;
  int locale{-1}, theme{-1};
  double scale{1};

  HWND C(int id) const { return controls[id]; }
  int Px(double logical) const { return static_cast<int>(std::lround(logical * scale)); }
  std::wstring T(std::string_view english, std::string_view russian) const {
    return Utf8ToWide(Translate(prefs.language, english, russian));
  }
  void Text(int id, std::string_view english, std::string_view russian) {
    Write(C(id), T(english, russian));
  }
  void Make(int id, wchar_t const* type, DWORD style) {
    controls[id] = CreateWindowExW(0, type, L"", WS_CHILD | style,
        0, 0, 1, 1, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
        GetModuleHandleW(nullptr), nullptr);
  }
  void NewLabel(int id) { Make(id, L"STATIC", SS_NOPREFIX | SS_LEFTNOWORDWRAP | SS_ENDELLIPSIS); }
  void Button(int id) { Make(id, L"BUTTON", WS_TABSTOP | BS_OWNERDRAW); }
  void Entry(int id, bool multiline = false, bool readonly = false) {
    Make(id, L"EDIT", WS_TABSTOP | WS_BORDER | ES_NOHIDESEL | (multiline ? ES_MULTILINE | ES_AUTOVSCROLL |
        WS_VSCROLL : ES_AUTOHSCROLL) | (readonly ? ES_READONLY : 0));
    SendMessageW(C(id), EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, MAKELPARAM(6, 6));
    if (id == Search || id >= Field) Observe(id);
  }
  void Observe(int id) {
    SetWindowSubclass(C(id), OnInput, 1, reinterpret_cast<DWORD_PTR>(this));
  }
  static LRESULT CALLBACK OnInput(HWND control, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR, DWORD_PTR data) {
    auto& self = *reinterpret_cast<Window*>(data);
    auto result = DefSubclassProc(control, msg, wp, lp);
    if (msg == WM_SETFOCUS || msg == WM_LBUTTONUP || msg == WM_KEYUP ||
        msg == WM_MOUSEWHEEL || msg == WM_VSCROLL) self.Schedule();
    if (msg == WM_NCDESTROY) RemoveWindowSubclass(control, OnInput, 1);
    return result;
  }

  void Build() {
    for (auto id : {Title, Summary, Heading, Metadata, Footer, ExtraHeading, EndpointLabel,
                    RecipientLabel, NameLabel, TokenLabel, JoinLabel}) NewLabel(id);
    for (auto id : {Orders, Team, History, Inbox, ThemeButton, LanguageButton, Add, Save, Cancel,
                    Toggle, Remove, CopyEndpoint, Invite, CopyToken, Join, Demo, ReadNotices}) Button(id);
    for (auto id : {Search, Recipient, Name, JoinToken}) Entry(id);
    for (auto id : {Endpoint, Token}) Entry(id, false, true);
    Entry(Extra, true, true);
    for (auto id : {FilterBox, SortBox, RoleBox}) {
      Make(id, L"COMBOBOX", WS_TABSTOP | WS_VSCROLL | CBS_DROPDOWNLIST);
    }
    for (int i = 0; i < static_cast<int>(keys.size()); ++i) {
      NewLabel(Label + i);
      Entry(Field + i, i == 2 || i == 8);
    }
    Make(Table, WC_LISTVIEWW, WS_TABSTOP | LVS_REPORT | LVS_SHOWSELALWAYS | LVS_SINGLESEL | WS_BORDER);
    Observe(Table);
    ListView_SetExtendedListViewStyle(C(Table), LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER | LVS_EX_LABELTIP);
    for (int i = 0; i < 5; ++i) {
      LVCOLUMNW column{};
      column.mask = LVCF_WIDTH | LVCF_TEXT | LVCF_FMT;
      column.cx = 100;
      column.pszText = const_cast<wchar_t*>(L"");
      column.fmt = i == 3 ? LVCFMT_RIGHT : LVCFMT_LEFT;
      ListView_InsertColumn(C(Table), i, &column);
    }
  }

  void Appearance(bool force = false) {
    if (!force && theme == static_cast<int>(prefs.theme)) return;
    theme = static_cast<int>(prefs.theme);
    bool useDark = prefs.theme == Theme::Dark;
    environment->Refresh({useDark ? UiThemeMode::kDark : UiThemeMode::kLight, false});
    scale = environment->scale();
    color = useDark ? dark : light;
    if (environment->high_contrast()) {
      auto bg = GetSysColor(COLOR_WINDOW), ink = GetSysColor(COLOR_WINDOWTEXT);
      auto selection = GetSysColor(COLOR_HIGHLIGHT);
      color = {bg,bg,ink,ink,ink,selection,GetSysColor(COLOR_HIGHLIGHTTEXT),selection,ink,ink,ink};
    }
    if (canvas) DeleteObject(canvas);
    if (paper) DeleteObject(paper);
    canvas = CreateSolidBrush(color.background);
    paper = CreateSolidBrush(color.surface);
    for (auto old : {regular, title, heading}) if (old) DeleteObject(old);
    auto font = [&](int height, int weight) {
      return CreateFontW(-Px(height * environment->text_scale()), 0, 0, 0, weight, FALSE,
          FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
          CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    };
    regular = font(14, FW_NORMAL);
    title = font(33, FW_SEMIBOLD);
    heading = font(21, FW_SEMIBOLD);
    for (int id = 0; id < static_cast<int>(controls.size()); ++id) if (C(id)) {
      auto current = id == Title ? title : id == Heading || id == ExtraHeading ? heading : regular;
      SendMessageW(C(id), WM_SETFONT, reinterpret_cast<WPARAM>(current), TRUE);
    }
    auto previous = rowImages;
    rowImages = ImageList_Create(Px(1), Px(39), ILC_COLOR32, 1, 1);
    ListView_SetImageList(C(Table), rowImages, LVSIL_SMALL);
    if (previous) ImageList_Destroy(previous);
    ListView_SetBkColor(C(Table), color.surface);
    ListView_SetTextColor(C(Table), color.text);
    ListView_SetTextBkColor(C(Table), color.surface);
    RedrawWindow(hwnd, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN);
  }

  void Measure(UiLayoutNode const& node, HDC dc,
               std::vector<UiLayoutMeasurement>& measurements) const {
    if (node.flow != UiLayoutFlow::kLeaf) {
      for (auto const& child : node.children) Measure(child, dc, measurements);
      return;
    }
    auto control = C(node.control_id);
    wchar_t klass[24]{};
    GetClassNameW(control, klass, static_cast<int>(std::size(klass)));
    UiLayoutMeasurement measured;
    measured.control_id = node.control_id;
    if (wcscmp(klass,L"Static") == 0 || wcscmp(klass,L"Button") == 0) {
      bool button = wcscmp(klass,L"Button") == 0;
      auto value = ReadWide(control);
      auto nativeFont = reinterpret_cast<HFONT>(SendMessageW(control,WM_GETFONT,0,0));
      auto previous = SelectObject(dc,nativeFont);
      SIZE size{};
      GetTextExtentPoint32W(dc,value.c_str(),static_cast<int>(value.size()),&size);
      SelectObject(dc,previous);
      measured.preferred_width = size.cx / scale + (button ? 20 : 0);
      measured.preferred_height = size.cy / scale + (button ? 9 : 0);
    }
    measurements.push_back(measured);
  }

  void Layout() {
    RECT client{};
    GetClientRect(hwnd, &client);
    auto width = client.right / scale;
    auto height = client.bottom / scale;
    bool compact = height < 650;
    bool narrow = width < 930;
    auto tabHeight = compact ? 27 : 33;
    auto header = Row({Leaf(Title, 300, compact ? 38 : 45, 1), Leaf(ThemeButton, 120, tabHeight),
                       Leaf(LanguageButton, 98, tabHeight)});
    auto tabs = Row({Leaf(Orders, 108, tabHeight), Leaf(Team, 111, tabHeight),
                     Leaf(History, 108, tabHeight), Leaf(Inbox, 149, tabHeight)});
    std::vector<UiLayoutNode> content{header, tabs};
    if (page == Page::Orders) {
      auto toolbar = Row({Leaf(Search, narrow ? 86 : 130, tabHeight, 1),
                          Leaf(FilterBox, narrow ? 92 : 105, tabHeight),
                          Leaf(SortBox, narrow ? 93 : 107, tabHeight), Leaf(Add, 105, tabHeight)}, 6);
      auto list = Column({Leaf(Summary, 330, 26), toolbar, Leaf(Table, 380, 150, 1)}, 8, 1);
      list.min_width = narrow ? 355 : 425;
      list.preferred_width = 600;
      auto field = [&](int i, int entryHeight = 28) {
        return compact
            ? Column({Leaf(Label+i,0,13),Leaf(Field+i,0,entryHeight)},1,1)
            : Input(Label+i,Field+i,entryHeight);
      };
      std::vector<UiLayoutNode> edit{Leaf(Heading,0,compact ? 23 : 29), Leaf(Metadata,0,compact ? 14 : 18)};
      if (!prefs.selected.empty() || prefs.editing) {
        if (compact) {
          edit.insert(edit.end(), {Row({field(0,22),field(1,22)}),field(2,34),
              Row({field(3,22),field(6,22)}),Row({field(4,22),field(5,22)}),
              field(7,22),field(8,31)});
        } else {
          edit.insert(edit.end(), {field(0),field(1),field(2,51),field(3),
              Row({field(4),field(5)}),Row({field(6),field(7)}),field(8,51)});
        }
        edit.push_back(Row({Leaf(Save,112,tabHeight,1),Leaf(Cancel,104,tabHeight)}));
        edit.push_back(Row({Leaf(Toggle,164,tabHeight,1),Leaf(Remove,100,tabHeight)}));
      }
      auto editor = Column(std::move(edit), compact ? 3 : 7);
      editor.min_width = narrow ? 300 : 350;
      editor.preferred_width = narrow ? 330 : width < 1120 ? 350 : 405;
      editor.max_width = 425;
      auto main = Row({list, editor}, narrow ? 13 : 24, 1);
      main.alignment = UiLayoutAlignment::kStretch;
      content.push_back(std::move(main));
    } else if (page == Page::Team) {
      std::vector<UiLayoutNode> tools{Input(EndpointLabel,Endpoint), Row({Leaf(CopyEndpoint,140,33)})};
      if (view.canInvite) {
        tools.insert(tools.end(), {Input(RecipientLabel,Recipient), Input(NameLabel,Name),
            Row({Leaf(RoleBox,145,32,1), Leaf(Invite,167,33)}), Input(TokenLabel,Token),
            Row({Leaf(CopyToken,160,33)})});
      }
      if (view.role == Role::Manager) tools.push_back(Row({Leaf(Demo,188,33)}));
      tools.insert(tools.end(), {Input(JoinLabel,JoinToken), Row({Leaf(Join,166,33)})});
      auto left = Column({Leaf(ExtraHeading,250,30), Leaf(Extra,280,140,1)}, 9, 1);
      auto main = Row({left, Column(std::move(tools), 8, 1)}, 24, 1);
      main.alignment = UiLayoutAlignment::kStretch;
      content.push_back(std::move(main));
    } else {
      content.push_back(Leaf(ExtraHeading,280,31));
      content.push_back(Leaf(Extra,400,150,1));
      if (page == Page::Inbox) content.push_back(Row({Leaf(ReadNotices,198,33)}));
    }
    content.push_back(Leaf(Footer,235,compact ? 18 : 24));
    auto root = Column(std::move(content),compact ? 7 : 12);
    root.padding = compact ? 12 : 24;
    std::vector<UiLayoutMeasurement> measurements;
    auto dc = GetDC(hwnd);
    Measure(root,dc,measurements);
    ReleaseDC(hwnd,dc);
    auto result = ComputeUiConstraintLayout(root,width,height,measurements);
    if (!result.valid) {
      layoutError = Utf8ToWide(result.error);
      if (!layoutFailed && IsWindowVisible(hwnd))
        MessageBoxW(hwnd,layoutError.c_str(),caption,MB_OK | MB_ICONERROR);
      layoutFailed = true;
      return;
    }
    std::array<bool, 240> visible{};
    for (auto const& rect : result.controls) {
      auto id = rect.control_id;
      visible[id] = true;
      auto height = id == FilterBox || id == SortBox || id == RoleBox ? 240 : Px(rect.height);
      SetWindowPos(C(id), nullptr, Px(rect.x), Px(rect.y), Px(rect.width), height,
                   SWP_NOACTIVATE | SWP_NOZORDER | SWP_SHOWWINDOW);
    }
    for (int id = 0; id < static_cast<int>(visible.size()); ++id) if (C(id) && !visible[id]) {
      ShowWindow(C(id), SW_HIDE);
    }
    if (page == Page::Orders) {
      RECT table{};
      GetClientRect(C(Table), &table);
      constexpr std::array sizes{28,19,16,15,22};
      for (int i = 0; i < static_cast<int>(sizes.size()); ++i) {
        ListView_SetColumnWidth(C(Table), i, table.right * sizes[i] / 100);
      }
    }
  }

  void Choice(int id, std::initializer_list<std::wstring> options, int current) {
    SendMessageW(C(id), CB_RESETCONTENT, 0, 0);
    for (auto const& item : options) SendMessageW(C(id), CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(item.c_str()));
    SendMessageW(C(id), CB_SETCURSEL, current, 0);
  }
  void Localize() {
    if (locale == static_cast<int>(prefs.language)) return;
    locale = static_cast<int>(prefs.language);
    Text(Title,"Book orders","Книжные заказы");
    Text(Orders,"Orders","Заказы"); Text(Team,"Workspace","Команда"); Text(History,"Activity","История");
    Text(Add,"+ New order","+ Новый заказ"); Text(Save,"Save order","Сохранить");
    Text(Cancel,"Cancel","Отмена"); Text(Remove,"Delete","Удалить");
    Text(EndpointLabel,"Your Æthernet ID","Ваш Æthernet ID"); Text(CopyEndpoint,"Copy ID","Копировать ID");
    Text(RecipientLabel,"Recipient's Æthernet ID","Æthernet ID участника");
    Text(NameLabel,"Participant's name","Имя участника"); Text(Invite,"Issue invitation","Создать приглашение");
    Text(TokenLabel,"Invitation to share","Код приглашения"); Text(CopyToken,"Copy invitation","Копировать код");
    Text(JoinLabel,"Invitation from another workspace","Код из другой команды");
    Text(Join,"Join workspace","Присоединиться"); Text(Demo,"Load 30 demo orders","Загрузить 30 примеров");
    Text(ReadNotices,"Mark all as read","Отметить прочитанными");
    auto prompt = T("Search orders","Поиск по заказам");
    SendMessageW(C(Search), EM_SETCUEBANNER, TRUE, reinterpret_cast<LPARAM>(prompt.c_str()));
    for (int i = 0; i < static_cast<int>(keys.size()); ++i) Text(Label+i,en[i],ru[i]);
    Choice(FilterBox,{T("All statuses","Все статусы"),T("Pending","В работе"),T("Completed","Завершён")},
           static_cast<int>(prefs.filter));
    Choice(SortBox,{T("Newest first","Сначала новые"),T("Oldest first","Сначала старые"),
           T("Customer","Покупатель"),T("Amount","Сумма")}, static_cast<int>(prefs.sort));
    auto role = static_cast<int>(SendMessageW(C(RoleBox), CB_GETCURSEL, 0, 0));
    Choice(RoleBox,{T("Employee","Сотрудник"),T("Manager","Менеджер")},std::max(0,role));
    std::array columns{T("Customer","Покупатель"),T("Platform","Канал"),T("Status","Статус"),
                       T("Amount","Сумма"),T("Created","Создан")};
    for (int i = 0; i < static_cast<int>(columns.size()); ++i) {
      LVCOLUMNW column{};
      column.mask = LVCF_TEXT;
      column.pszText = columns[i].data();
      ListView_SetColumn(C(Table),i,&column);
    }
  }
  void ScrollTo(int index) {
    int count = ListView_GetItemCount(C(Table));
    if (!count) return;
    RECT row{};
    int top = ListView_GetTopIndex(C(Table));
    if (ListView_GetItemRect(C(Table), 0, &row, LVIR_BOUNDS)) {
      ListView_Scroll(C(Table), 0, (std::clamp(index,0,count-1) - top) * (row.bottom-row.top));
    }
  }
  void Highlight() {
    ListView_SetItemState(C(Table),-1,0,LVIS_SELECTED | LVIS_FOCUSED);
    auto it = std::find_if(rows.begin(),rows.end(),[&](auto const& row) { return row.id == prefs.selected; });
    if (it != rows.end()) ListView_SetItemState(C(Table),static_cast<int>(it-rows.begin()),
        LVIS_SELECTED | LVIS_FOCUSED,LVIS_SELECTED | LVIS_FOCUSED);
  }
  void RebuildTable() {
    view.preferences = prefs;
    std::vector<RowData> incoming;
    for (auto order : VisibleOrders(view)) {
      incoming.push_back({order->id,{Utf8ToWide(order->customer),Utf8ToWide(order->platform),
          order->completed ? T("Completed","Завершён") : T("Pending","В работе"),
          Utf8ToWide(FormatAmount(order->amountMinor) + " " + order->currency),
          Utf8ToWide(FormatDate(order->createdAt))},order->completed});
    }
    if (incoming == rows) return;
    SendMessageW(C(Table), WM_SETREDRAW, FALSE, 0);
    ListView_DeleteAllItems(C(Table));
    rows = std::move(incoming);
    for (int i = 0; i < static_cast<int>(rows.size()); ++i) {
      auto& cells = rows[i].cells;
      LVITEMW row{};
      row.mask = LVIF_TEXT;
      row.iItem = i;
      row.pszText = cells[0].data();
      ListView_InsertItem(C(Table),&row);
      for (int sub = 1; sub < static_cast<int>(cells.size()); ++sub) {
        ListView_SetItemText(C(Table),i,sub,cells[sub].data());
      }
    }
    Highlight();
    ScrollTo(prefs.scroll);
    SendMessageW(C(Table),WM_SETREDRAW,TRUE,0);
    InvalidateRect(C(Table),nullptr,TRUE);
  }
  Order const* Selected() const {
    auto it = std::find_if(view.orders.begin(),view.orders.end(),
        [&](auto const& order) { return order.id == prefs.selected; });
    return it == view.orders.end() ? nullptr : &*it;
  }
  void SetDraft(Order const& order) {
    std::array values{Utf8ToWide(order.customer),Utf8ToWide(order.email),Lines(JoinBooks(order.books)),
        Utf8ToWide(order.platform), (order.amountMinor || !order.id.empty()) ? Utf8ToWide(FormatAmount(order.amountMinor)) : L"",
        Utf8ToWide(order.currency),Utf8ToWide(order.assignee),Utf8ToWide(order.reference),Lines(order.notes)};
    for (int i = 0; i < static_cast<int>(values.size()); ++i) {
      if (ReadWide(C(Field+i)) != values[i]) Write(C(Field+i),values[i]);
    }
  }
  bool GetDraft(Order& order) {
    order.customer = Read(C(Field));
    order.email = Read(C(Field+1));
    order.books = SplitBooks(Read(C(Field+2)));
    order.platform = Read(C(Field+3));
    auto valid = ParseAmount(Read(C(Field+4)),order.amountMinor);
    order.currency = Read(C(Field+5));
    order.assignee = Read(C(Field+6));
    if (view.version >= 2) order.reference = Read(C(Field+7));
    order.notes = Read(C(Field+8));
    order.notes.erase(std::remove(order.notes.begin(),order.notes.end(),'\r'),order.notes.end());
    return valid;
  }

  void Render() {
    restoring = true;
    Appearance();
    Localize();
    auto unread = std::count_if(view.notices.begin(),view.notices.end(),[](auto const& n) { return !n.read; });
    Write(C(Inbox),T("Inbox","Уведомления") + (unread ? L"  " + std::to_wstring(unread) : L""));
    bool darkMode = prefs.theme == Theme::Dark;
    Text(ThemeButton,darkMode ? "Light theme" : "Dark theme",darkMode ? "Светлая тема" : "Тёмная тема");
    Write(C(LanguageButton),prefs.language == Language::English ? L"Русский" : L"English");
    auto status = !view.ready ? T("Opening workspace…","Открытие рабочего пространства…") :
        view.online ? T("Æthernet connected","Æthernet подключён") :
        T("Offline · changes saved locally","Без сети · изменения сохраняются локально");
    if (!view.status.empty()) status += L"    ·    " + Utf8ToWide(StatusText(view.preferences.language, view.status));
    Write(C(Footer),status);
    if (page == Page::Orders) RenderOrders(); else RenderExtra(unread != 0);
    Layout();
    restoring = false;
  }

  void RenderOrders() {
    auto waiting = std::count_if(view.orders.begin(),view.orders.end(),[](auto const& order) { return !order.completed; });
    Write(C(Summary),std::to_wstring(view.orders.size()) + T(" orders    ·    "," заказов    ·    ") +
        std::to_wstring(waiting) + T(" pending    ·    "," в работе    ·    ") +
        std::to_wstring(view.orders.size()-waiting) + T(" completed"," завершено"));
    EnableWindow(C(Add),view.ready);
    auto order = Selected();
    RebuildTable();
    if (prefs.editing && prefs.selected.empty()) Text(Heading,"New order","Новый заказ");
    else if (order) Text(Heading,"Order details","Данные заказа");
    else Text(Heading,"Select an order","Выберите заказ");
    std::wstring metadata;
    if (order) {
      metadata = Utf8ToWide(FormatDate(order->createdAt)) + L"  ·  " + Utf8ToWide(order->lastAuthor);
      if (order->completed && order->completedAt) metadata = T("Completed ","Завершён ") +
          Utf8ToWide(FormatDate(order->completedAt)) + L"  ·  " + Utf8ToWide(order->lastAuthor);
      if (!prefs.editing) { SetDraft(*order); before = *order; }
    }
    Write(C(Metadata),metadata);
    bool done = order && order->completed;
    Text(Toggle,done ? "Reopen order" : "Mark completed",done ? "Вернуть в работу" : "Завершить заказ");
    EnableWindow(C(Toggle),order && view.ready);
    EnableWindow(C(Remove),order && view.ready && view.role == Role::Manager);
    EnableWindow(C(Save),prefs.editing && !saving && view.ready && (prefs.selected.empty() || order));
    EnableWindow(C(Cancel),prefs.editing);
    for (int i = 0; i < static_cast<int>(keys.size()); ++i) {
      EnableWindow(C(Field+i),view.ready && (order || prefs.editing) && (i != 7 || view.version >= 2));
    }
  }
  void RenderExtra(bool unread) {
    std::wstring content;
    if (page == Page::Team) {
      Text(ExtraHeading,"Workspace members","Участники команды");
      for (auto const& member : view.members) {
        content += Utf8ToWide(member.name) + L"  ·  " +
            (member.role == Role::Manager ? T("Manager","Менеджер") : T("Employee","Сотрудник")) + L"\r\n";
        if (!member.endpoint.empty()) content += Utf8ToWide(member.endpoint) + L"\r\n";
        content += L"\r\n";
      }
      if (content.empty()) content = T("No confirmed participants yet.","Подтверждённых участников пока нет.");
      Write(C(Endpoint),Utf8ToWide(view.endpoint));
      Write(C(Token),Utf8ToWide(view.invite));
      EnableWindow(C(Invite),view.canInvite && !view.endpoint.empty());
      EnableWindow(C(CopyEndpoint),!view.endpoint.empty());
      EnableWindow(C(CopyToken),!view.invite.empty());
      EnableWindow(C(Demo),view.role == Role::Manager && view.orders.empty());
      EnableWindow(C(Join),view.ready);
    } else if (page == Page::History) {
      Text(ExtraHeading,"Order activity","История заказов");
      std::array names{T("Created","Создан"),T("Edited","Изменён"),T("Completed","Завершён"),
          T("Reopened","Возвращён в работу"),T("Deleted","Удалён"),T("Invited","Приглашён")};
      for (auto const& activity : view.history) {
        content += names[static_cast<int>(activity.change)] + L"  ·  " + Utf8ToWide(activity.author) +
            L"  ·  " + Utf8ToWide(FormatDate(activity.time)) + L"\r\n" +
            Lines(activity.detail) + L"\r\n" + Utf8ToWide(activity.orderId) + L"\r\n\r\n";
      }
      if (content.empty()) content = T("No activity yet.","История пока пуста.");
    } else {
      Text(ExtraHeading,"Completion notifications","Уведомления о завершении");
      for (auto const& notice : view.notices) {
        if (!notice.read) content += L"●  ";
        content += Utf8ToWide(notice.customer) + L"  ·  " + Utf8ToWide(notice.author) + L"  ·  " +
            Utf8ToWide(FormatDate(notice.time)) + L"\r\n" + Utf8ToWide(notice.orderId) + L"\r\n\r\n";
      }
      if (content.empty()) content = T("No notifications yet.","Уведомлений пока нет.");
      EnableWindow(C(ReadNotices),unread);
    }
    if (ReadWide(C(Extra)) != content) Write(C(Extra),content);
  }

  void Schedule() {
    if (!restoring && restored && !closing && page == Page::Orders) SetTimer(hwnd,checkpoint,100,nullptr);
  }
  void Persist() {
    KillTimer(hwnd,checkpoint);
    if (!session || !restored) return;
    if (page == Page::Orders) {
      prefs.scroll = ListView_GetTopIndex(C(Table));
      auto focus = GetFocus();
      int id = focus ? GetDlgCtrlID(focus) : 0;
      if (id == Search || (id >= Field && id < Field + static_cast<int>(keys.size()))) {
        prefs.field = id == Search ? "search" : std::string(keys[id - Field]);
        DWORD start{}, end{};
        SendMessageW(focus,EM_GETSEL,reinterpret_cast<WPARAM>(&start),reinterpret_cast<LPARAM>(&end));
        prefs.selectionStart = start;
        prefs.selectionEnd = end;
      }
      if (prefs.editing) GetDraft(prefs.draft);
    }
    session->SavePreferences(prefs);
  }

  void FinishSave(std::string const& previousStatus) {
    if (!saving) return;
    if (view.preferences.editing || view.preferences.selected.empty()) {
      if (previousStatus != view.status && !view.status.empty()) saving.reset();
      return;
    }
    prefs.selected = view.preferences.selected;
    prefs.editing = false;
    prefs.draft = {};
    saving.reset();
  }

  void Publish() {
    if (!session || closing) return;
    auto previous = std::move(view.status);
    view = session->GetView();
    auto first = view.ready && !restored;
    if (first) {
      restored = true;
      prefs = view.preferences;
      locale = -1;
      restoring = true;
      Write(C(Search),Utf8ToWide(prefs.search));
      if (prefs.editing) {
        if (auto order = Selected()) before = *order;
        SetDraft(prefs.draft);
      }
      restoring = false;
    }
    if (view.ready && !firstInvite.empty()) {
      session->Submit({.action=Action::Join,.invite=std::exchange(firstInvite,{})});
    }
    FinishSave(previous);
    Render();
    if (first) {
      restoring = true;
      ScrollTo(prefs.scroll);
      restoring = false;
      focusPending = !prefs.field.empty();
      PostMessageW(hwnd,restoreFocus,0,0);
    }
  }

  void RestoreInputFocus() {
    if (!focusPending || GetActiveWindow() != hwnd) return;
    auto field = std::find(keys.begin(),keys.end(),prefs.field);
    auto target = prefs.field == "search" ? C(Search) :
        field != keys.end() ? C(Field + static_cast<int>(field-keys.begin())) : nullptr;
    focusPending = false;
    if (!target || !IsWindowVisible(target) || !IsWindowEnabled(target)) return;
    restoring = true;
    SetFocus(target);
    SendMessageW(target,EM_SETSEL,prefs.selectionStart,prefs.selectionEnd);
    restoring = false;
  }

  bool Discard() const {
    return !prefs.editing || MessageBoxW(hwnd,T("Discard unsaved order changes?",
        "Отменить несохранённые правки?").c_str(),caption,MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) == IDYES;
  }
  void Select(std::string id) {
    if (id == prefs.selected) return;
    if (!Discard()) {
      restoring = true;
      Highlight();
      restoring = false;
      return;
    }
    prefs.selected = std::move(id);
    prefs.editing = false;
    prefs.draft = {};
    prefs.field.clear();
    saving.reset();
    Render();
    Persist();
  }
  void Navigate(Page next) {
    if (next == page) return;
    Persist();
    page = next;
    Render();
    RedrawWindow(hwnd,nullptr,nullptr,RDW_INVALIDATE | RDW_ALLCHILDREN);
  }
  void Fresh() {
    if (!Discard()) return;
    before = {};
    prefs.selected.clear();
    prefs.editing = true;
    prefs.draft = {.currency="USD"};
    saving.reset();
    restoring = true;
    Highlight();
    SetDraft(prefs.draft);
    restoring = false;
    Render();
    SetFocus(C(Field));
    Persist();
  }
  void SubmitOrder() {
    auto draft = prefs.draft;
    if (!GetDraft(draft)) {
      MessageBoxW(hwnd,T("Enter an amount such as 29.95.","Укажите сумму, например 29,95.").c_str(),
                  caption,MB_OK | MB_ICONWARNING);
      SetFocus(C(Field+4));
      return;
    }
    if (draft.customer.empty() || draft.email.empty() || draft.books.empty() ||
        draft.platform.empty() || draft.currency.empty()) {
      MessageBoxW(hwnd,T("Enter the customer, email, titles, platform and currency.",
          "Заполните покупателя, email, названия, канал продаж и валюту.").c_str(),caption,MB_OK | MB_ICONWARNING);
      return;
    }
    Persist();
    saving = draft;
    EnableWindow(C(Save),FALSE);
    session->Submit({.action=prefs.selected.empty() ? Action::Create : Action::Edit,
                     .order=std::move(draft),.before=before,.id=prefs.selected});
  }

  void CommandEvent(int id, int code) {
    if (!session || restoring || closing) return;
    if ((id == Search && code == EN_CHANGE) || ((id == SortBox || id == FilterBox) && code == CBN_SELCHANGE)) {
      prefs.search = Read(C(Search));
      prefs.filter = static_cast<Filter>(SendMessageW(C(FilterBox),CB_GETCURSEL,0,0));
      prefs.sort = static_cast<Sort>(SendMessageW(C(SortBox),CB_GETCURSEL,0,0));
      prefs.scroll = 0;
      Render(); Schedule();
      return;
    }
    if (id >= Field && id < Field+static_cast<int>(keys.size()) && code == EN_CHANGE) {
      if (!prefs.editing) {
        auto order = Selected();
        if (!order) return;
        before = *order;
        prefs.draft = *order;
        prefs.editing = true;
        EnableWindow(C(Save),TRUE);
        EnableWindow(C(Cancel),TRUE);
      }
      Schedule();
      return;
    }
    if (code != BN_CLICKED) return;
    switch (id) {
      case Orders: Navigate(Page::Orders); break;
      case Team: Navigate(Page::Team); break;
      case History: Navigate(Page::History); break;
      case Inbox: Navigate(Page::Inbox); break;
      case ThemeButton:
        prefs.theme = prefs.theme == Theme::Dark ? Theme::Light : Theme::Dark;
        Render(); Persist(); break;
      case LanguageButton:
        prefs.language = prefs.language == Language::English ? Language::Russian : Language::English;
        Render(); Persist(); break;
      case Add: Fresh(); break;
      case Save: SubmitOrder(); break;
      case Cancel:
        prefs.editing = false; prefs.draft = {}; saving.reset(); Render(); Persist(); break;
      case Toggle:
        if (auto order = Selected()) session->Submit({.action=Action::SetCompleted,.id=order->id,
                                                       .completed=!order->completed});
        break;
      case Remove:
        if (auto order = Selected(); order && MessageBoxW(hwnd,T("Delete the selected order?",
            "Удалить выбранный заказ?").c_str(),caption,MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) == IDYES) {
          session->Submit({.action=Action::Delete,.id=order->id});
          prefs.selected.clear(); prefs.editing=false; prefs.draft={}; saving.reset(); Render(); Persist();
        }
        break;
      case CopyEndpoint:
      case CopyToken:
        if (!Copy(hwnd,ReadWide(C(id==CopyEndpoint ? Endpoint : Token)))) {
          MessageBoxW(hwnd,T("Clipboard unavailable.","Буфер обмена недоступен.").c_str(),
                      caption,MB_OK | MB_ICONWARNING);
        }
        break;
      case Invite:
        session->Submit({.action=Action::Invite,.endpoint=Read(C(Recipient)),.name=Read(C(Name)),
            .role=static_cast<Role>(SendMessageW(C(RoleBox),CB_GETCURSEL,0,0))});
        break;
      case Join: session->Submit({.action=Action::Join,.invite=Read(C(JoinToken))}); break;
      case Demo: session->Submit({.action=Action::LoadDemo}); break;
      case ReadNotices:
        for (auto const& notice : view.notices) if (!notice.read) {
          session->Submit({.action=Action::ReadNotice,.id=notice.id});
        }
        break;
    }
  }
  LRESULT DrawList(NMLVCUSTOMDRAW& draw) {
    auto& state = draw.nmcd;
    if (state.dwDrawStage == CDDS_PREPAINT) return CDRF_NOTIFYITEMDRAW;
    if (state.dwDrawStage == CDDS_ITEMPREPAINT) return CDRF_NOTIFYSUBITEMDRAW;
    auto index = static_cast<std::size_t>(state.dwItemSpec);
    if (state.dwDrawStage != (CDDS_ITEMPREPAINT|CDDS_SUBITEM) || index >= rows.size()) return CDRF_DODEFAULT;
    bool selected = rows[index].id == prefs.selected;
    bool contrast = environment->high_contrast();
    draw.clrTextBk = selected ? color.selected : index % 2 ? color.background : color.surface;
    draw.clrText = draw.iSubItem == 2 && !contrast ? (rows[index].completed ? color.green : color.amber) : color.text;
    if (selected && contrast) draw.clrText = color.onAccent;
    state.uItemState &= ~(CDIS_SELECTED | CDIS_FOCUS);
    return CDRF_NEWFONT;
  }
  LRESULT Notify(NMHDR* header) {
    if (header->idFrom != Table) return 0;
    if (header->code == NM_CUSTOMDRAW) return DrawList(*reinterpret_cast<NMLVCUSTOMDRAW*>(header));
    if (header->code == LVN_ENDSCROLL) Schedule();
    if (!restoring && header->code == LVN_ITEMCHANGED) {
      auto change = reinterpret_cast<NMLISTVIEW*>(header);
      if (change->iItem >= 0 && (change->uNewState & LVIS_SELECTED) && !(change->uOldState & LVIS_SELECTED)) {
        PostMessageW(hwnd,selectRow,static_cast<WPARAM>(change->iItem),0);
      }
    }
    if (!restoring && header->code == LVN_COLUMNCLICK) {
      auto index = reinterpret_cast<NMLISTVIEW*>(header)->iSubItem;
      if (index == 0 || index == 3 || index == 4) {
        prefs.sort = index == 0 ? Sort::Customer : index == 3 ? Sort::Amount :
            (prefs.sort == Sort::Newest ? Sort::Oldest : Sort::Newest);
        SendMessageW(C(SortBox),CB_SETCURSEL,static_cast<int>(prefs.sort),0);
        Render(); Schedule();
      }
    }
    return 0;
  }
  LRESULT DrawButton(DRAWITEMSTRUCT const& item) {
    auto id = item.CtlID;
    bool primary = id == Add || id == Save || id == Invite || id == Join;
    bool active = (id == Orders && page == Page::Orders) || (id == Team && page == Page::Team) ||
        (id == History && page == Page::History) || (id == Inbox && page == Page::Inbox);
    bool disabled = (item.itemState & ODS_DISABLED) != 0;
    bool down = (item.itemState & ODS_SELECTED) != 0;
    auto fill = disabled ? color.background : primary ? color.accent :
        active || down ? color.selected : color.surface;
    auto ink = disabled ? color.muted : primary || ((active || down) && environment->high_contrast()) ?
        color.onAccent : id == Remove ? color.danger : color.text;
    RECT area = item.rcItem;
    FillRect(item.hDC,&area,canvas);
    auto brush = CreateSolidBrush(fill);
    auto pen = CreatePen(PS_SOLID,1,primary && !disabled ? color.accent : color.border);
    auto oldBrush = SelectObject(item.hDC,brush);
    auto oldPen = SelectObject(item.hDC,pen);
    RoundRect(item.hDC,area.left,area.top,area.right,area.bottom,Px(9),Px(9));
    SelectObject(item.hDC,oldPen);
    SelectObject(item.hDC,oldBrush);
    DeleteObject(brush);
    DeleteObject(pen);
    SelectObject(item.hDC,regular);
    SetBkMode(item.hDC,TRANSPARENT);
    SetTextColor(item.hDC,ink);
    auto text = ReadWide(item.hwndItem);
    DrawTextW(item.hDC,text.c_str(),static_cast<int>(text.size()),&area,
              DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
    if (item.itemState & ODS_FOCUS) {
      InflateRect(&area,-3,-3);
      DrawFocusRect(item.hDC,&area);
    }
    return TRUE;
  }

  LRESULT Dispatch(UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
      case WM_CREATE:
        environment = std::make_unique<WinUiEnvironment>(hwnd);
        Build(); Render(); return layoutFailed ? -1 : 0;
      case WM_SIZE: if (C(Title)) Layout(); return 0;
      case WM_ACTIVATE:
        if (LOWORD(wp) != WA_INACTIVE && focusPending) PostMessageW(hwnd,restoreFocus,0,0);
        break;
      case WM_GETMINMAXINFO:
        reinterpret_cast<MINMAXINFO*>(lp)->ptMinTrackSize={Px(880),Px(750)};
        return 0;
      case WM_DPICHANGED: {
        auto frame = reinterpret_cast<RECT*>(lp);
        SetWindowPos(hwnd,nullptr,frame->left,frame->top,frame->right-frame->left,frame->bottom-frame->top,
                     SWP_NOZORDER | SWP_NOACTIVATE);
        if (environment) { Appearance(true); Layout(); }
        return 0;
      }
      case WM_SETTINGCHANGE:
      case WM_SYSCOLORCHANGE:
        if (environment) { Appearance(true); Layout(); }
        break;
      case kWinPresentationSettingsChanged:
        if (environment && environment->AcceptsNotification(wp)) { Appearance(true); Layout(); }
        return 0;
      case WM_ERASEBKGND: {
        RECT area{};
        GetClientRect(hwnd,&area);
        FillRect(reinterpret_cast<HDC>(wp),&area,canvas);
        return 1;
      }
      case WM_CTLCOLORSTATIC:
      case WM_CTLCOLOREDIT:
      case WM_CTLCOLORLISTBOX: {
        auto dc = reinterpret_cast<HDC>(wp);
        auto id = GetDlgCtrlID(reinterpret_cast<HWND>(lp));
        bool entry = id >= Field || id == Extra || id == Search || id == Endpoint || id == Token ||
            id == Recipient || id == Name || id == JoinToken || id == FilterBox || id == SortBox || id == RoleBox;
        SetTextColor(dc,(id==Footer || id==Metadata) ? color.muted : color.text);
        SetBkColor(dc,entry ? color.surface : color.background);
        return reinterpret_cast<LRESULT>(entry ? paper : canvas);
      }
      case WM_DRAWITEM: return DrawButton(*reinterpret_cast<DRAWITEMSTRUCT*>(lp));
      case WM_NOTIFY: return Notify(reinterpret_cast<NMHDR*>(lp));
      case WM_COMMAND: CommandEvent(LOWORD(wp),HIWORD(wp)); return 0;
      case WM_TIMER: if (wp == checkpoint) Persist(); return 0;
      case published: Publish(); return 0;
      case restoreFocus: RestoreInputFocus(); return 0;
      case selectRow:
        if (wp < rows.size()) Select(rows[wp].id);
        return 0;
      case WM_QUERYENDSESSION: Persist(); return TRUE;
      case WM_CLOSE:
        Persist(); closing=true; if (session) session->Stop();
        DestroyWindow(hwnd); return 0;
      case WM_ENDSESSION:
        if (wp && session) session->Stop();
        return 0;
      case WM_DESTROY:
        if (rowImages) { ListView_SetImageList(C(Table),nullptr,LVSIL_SMALL); ImageList_Destroy(rowImages); }
        for (auto font : {regular,title,heading}) if (font) DeleteObject(font);
        if (canvas) DeleteObject(canvas);
        if (paper) DeleteObject(paper);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd,msg,wp,lp);
  }
};

LRESULT CALLBACK Procedure(HWND hwnd, UINT message, WPARAM wp, LPARAM lp) {
  auto window = reinterpret_cast<Window*>(GetWindowLongPtrW(hwnd,GWLP_USERDATA));
  if (message == WM_NCCREATE) {
    window = static_cast<Window*>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams);
    window->hwnd = hwnd;
    SetWindowLongPtrW(hwnd,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(window));
  }
  return window ? window->Dispatch(message,wp,lp) : DefWindowProcW(hwnd,message,wp,lp);
}

struct Startup { Options options; std::string invite; };
std::optional<Startup> ParseStartup() {
  Startup start;
  start.options.language = PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_RUSSIAN ?
      Language::Russian : Language::English;
  int count{};
  auto** args = CommandLineToArgvW(GetCommandLineW(),&count);
  if (!args) return std::nullopt;
  bool valid = true;
  for (int i = 1; i < count && valid; ++i) {
    std::wstring_view arg = args[i];
    if (arg == L"--offline") start.options.network = false;
    else if (arg == L"--profile" && i+1 < count) start.options.profile = args[++i];
    else if (arg == L"--name" && i+1 < count) start.options.name = WideToUtf8(args[++i]);
    else if (arg == L"--join" && i+1 < count) start.invite = WideToUtf8(args[++i]);
    else if (arg == L"--lang" && i+1 < count) {
      auto value = std::wstring_view(args[++i]);
      valid = value == L"en" || value == L"ru";
      start.options.language = value == L"ru" ? Language::Russian : Language::English;
    } else if (arg == L"--version" && i+1 < count) {
      auto value = std::wstring_view(args[++i]);
      valid = value == L"1" || value == L"2";
      start.options.version = value == L"1" ? 1 : 2;
    } else valid = false;
  }
  LocalFree(args);
  if (start.options.profile.empty()) {
    PWSTR directory{};
    if (FAILED(SHGetKnownFolderPath(FOLDERID_LocalAppData,0,nullptr,&directory))) return std::nullopt;
    start.options.profile = std::filesystem::path(directory) / L"AppTraverse" / L"BookOrders";
    CoTaskMemFree(directory);
  }
  std::error_code error;
  start.options.profile = std::filesystem::absolute(start.options.profile,error).lexically_normal();
  if (!valid || error) return std::nullopt;
  return start;
}
std::wstring MutexName(std::filesystem::path const& path) {
  auto lower = path.wstring();
  CharLowerBuffW(lower.data(),static_cast<DWORD>(lower.size()));
  std::uint64_t hash = 14695981039346656037ULL;
  for (auto ch : lower) {
    hash ^= static_cast<std::uint64_t>(ch);
    hash *= 1099511628211ULL;
  }
  return L"Local\\AppTraverse.BookOrders." + std::to_wstring(hash);
}
}  // namespace

int APIENTRY wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int show) {
  auto start = ParseStartup();
  if (!start) {
    MessageBoxW(nullptr,L"book_orders [--profile PATH] [--name NAME] [--offline] "
        L"[--lang en|ru] [--join INVITATION] [--version 1|2]",caption,MB_OK | MB_ICONERROR);
    return 1;
  }
  auto lock = CreateMutexW(nullptr,FALSE,MutexName(start->options.profile).c_str());
  if (!lock || GetLastError() == ERROR_ALREADY_EXISTS) {
    if (lock) CloseHandle(lock);
    MessageBoxW(nullptr,L"The profile is already in use or could not be opened.",caption,MB_OK | MB_ICONERROR);
    return 1;
  }
  EnsureWinProcessDpiAwareness();
  INITCOMMONCONTROLSEX classes{sizeof(classes),ICC_LISTVIEW_CLASSES | ICC_STANDARD_CLASSES};
  InitCommonControlsEx(&classes);
  WNDCLASSEXW settings{};
  settings.cbSize = sizeof(settings);
  settings.hInstance = instance;
  settings.lpfnWndProc = Procedure;
  settings.lpszClassName = windowClass;
  settings.hCursor = LoadCursorW(nullptr,IDC_ARROW);
  settings.hIcon = LoadIconW(nullptr,IDI_APPLICATION);
  if (!RegisterClassExW(&settings)) { CloseHandle(lock); return 1; }
  Window window;
  window.prefs.language = start->options.language;
  window.firstInvite = std::move(start->invite);
  auto handle = CreateWindowExW(WS_EX_CONTROLPARENT,windowClass,caption,
      WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,CW_USEDEFAULT,CW_USEDEFAULT,1210,820,
      nullptr,nullptr,instance,&window);
  if (!handle) {
    if (!window.layoutError.empty()) MessageBoxW(nullptr,window.layoutError.c_str(),caption,MB_OK | MB_ICONERROR);
    CloseHandle(lock);
    return 1;
  }
  window.session = std::make_unique<Session>(std::move(start->options),
      [handle] { PostMessageW(handle,published,0,0); });
  ShowWindow(handle,show);
  window.Publish();
  MSG message{};
  while (GetMessageW(&message,nullptr,0,0)>0) {
    if (!IsDialogMessageW(handle,&message)) {
      TranslateMessage(&message);
      DispatchMessageW(&message);
    }
  }
  window.session.reset();
  CloseHandle(lock);
  return static_cast<int>(message.wParam);
}

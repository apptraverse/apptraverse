package app.bookorders.nativeapp;

import android.app.Activity;
import android.app.AlertDialog;
import android.content.ClipData;
import android.content.ClipboardManager;
import android.content.Intent;
import android.content.res.ColorStateList;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.text.Editable;
import android.text.InputType;
import android.text.TextWatcher;
import android.view.Gravity;
import android.view.View;
import android.view.ViewGroup;
import android.view.inputmethod.InputMethodManager;
import android.widget.Button;
import android.widget.EditText;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;

import org.json.JSONArray;
import org.json.JSONException;
import org.json.JSONObject;

import java.math.BigDecimal;
import java.util.Locale;

public final class MainActivity extends Activity {
    static { System.loadLibrary("book_orders_android"); }

    private static final int CREATE = 0, EDIT = 1, DELETE = 2, COMPLETE = 3;
    private static final int INVITE = 4, JOIN = 5, READ = 6, DEMO = 7;
    private static final String[] KEYS = {"id", "customer", "email", "books", "platform",
            "amount", "currency", "notes", "assignee", "reference"};

    private native long nOpen(String profile, boolean russian);
    private native void nClose(long handle);
    private native String nView(long handle);
    private native void nCommand(long handle, int action, String id, String endpoint, String name,
                                 String invite, int role, boolean completed, String[] fields, String[] before);
    private native void nPrefs(long handle, String selected, String search, String field,
                               int filter, int sort, int theme, int language, int scroll,
                               int start, int end, boolean editing, String[] draft);

    private final Handler ui = new Handler(Looper.getMainLooper());
    private final Runnable preferenceWrite = this::persist;
    private long session;
    private JSONObject snapshot = new JSONObject();
    private boolean restored, rendering, editing, saving;
    private int language, theme, sort, filter, scroll, start, end;
    private String selected = "", query = "", field = "", inviteLink = "", cardsStamp = "";
    private String[] draft = fields(new JSONObject()), before;
    private int canvas, paper, ink, muted, border, brand, brandText, completedFill, completedInk,
            pendingFill, pendingInk;
    private LinearLayout root, cards;
    private ScrollView orderScroll;
    private TextView connection, feedback;
    private TrackedEdit focusRestore;
    private String renderedDetail = "";

    @Override public void onCreate(Bundle state) {
        super.onCreate(state);
        language = Locale.getDefault().getLanguage().equals("ru") ? 1 : 0;
        if (getIntent().getDataString() != null) inviteLink = getIntent().getDataString();
        session = nOpen(getFilesDir().getAbsolutePath() + "/book-orders", language == 1);
        draw();
        refresh();
    }

    @Override public void onNewIntent(Intent intent) {
        super.onNewIntent(intent);
        if (intent.getDataString() != null) {
            inviteLink = intent.getDataString();
            useInvite();
        }
    }

    @Override protected void onPause() {
        persist();
        super.onPause();
    }

    @Override protected void onDestroy() {
        ui.removeCallbacksAndMessages(null);
        final long handle = session;
        session = 0;
        if (handle != 0) nClose(handle);
        super.onDestroy();
    }

    @Override public void onBackPressed() {
        if (editing) leaveEditor();
        else if (!selected.isEmpty()) showList();
        else super.onBackPressed();
    }

    @SuppressWarnings("unused") private void onNativeChanged() { ui.post(this::refresh); }

    private void refresh() {
        if (session == 0) return;
        try { snapshot = new JSONObject(nView(session)); }
        catch (JSONException error) {
            feedback.setText(t("Could not read the order view", "Не удалось открыть заказы"));
            return;
        }
        if (!restored && snapshot.optBoolean("ready")) {
            restored = true;
            JSONObject values = snapshot.optJSONObject("prefs");
            selected = values.optString("selected");
            query = values.optString("search");
            field = values.optString("field");
            filter = values.optInt("filter");
            sort = values.optInt("sort");
            theme = values.optInt("theme");
            language = values.optInt("language");
            scroll = values.optInt("scroll");
            start = values.optInt("start");
            end = values.optInt("end");
            editing = values.optBoolean("editing");
            draft = fields(values.optJSONObject("draft"));
            before = fields(order(selected));
            draw();
            useInvite();
        } else if (saving) {
            JSONObject values = snapshot.optJSONObject("prefs");
            if (values != null && !values.optBoolean("editing") && snapshot.optString("status").isEmpty()) {
                selected = values.optString("selected");
                editing = false;
                saving = false;
                field = "";
                draft = fields(new JSONObject());
                draw();
            } else if (snapshot.optString("status").endsWith("-failed") ||
                    snapshot.optString("status").equals("invalid-input")) {
                saving = false;
            }
        } else if (!editing && !selected.isEmpty() && !order(selected).toString().equals(renderedDetail)) {
            draw();
        }
        updateStatus();
        updateCards();
    }

    private String t(String en, String ru) { return language == 1 ? ru : en; }
    private int dp(int value) { return Math.round(value * getResources().getDisplayMetrics().density); }

    private void palette() {
        boolean dark = theme == 1;
        canvas = dark ? 0xff161923 : 0xfff3f4f9;
        paper = dark ? 0xff202433 : 0xffffffff;
        ink = dark ? 0xffeef0fa : 0xff202438;
        muted = dark ? 0xffadb6cc : 0xff5b637c;
        border = dark ? 0xff3b435a : 0xffdbe0ec;
        brand = dark ? 0xffc7ccff : 0xff303c8a;
        brandText = dark ? 0xff202449 : 0xffffffff;
        completedFill = dark ? 0xff173b35 : 0xffdff4eb;
        completedInk = dark ? 0xffa8edcd : 0xff165c42;
        pendingFill = dark ? 0xff49351f : 0xffffedd3;
        pendingInk = dark ? 0xffffd59b : 0xff713f09;
    }

    private void draw() {
        rendering = true;
        palette();
        getWindow().setStatusBarColor(canvas);
        getWindow().setNavigationBarColor(canvas);
        getWindow().getDecorView().setSystemUiVisibility(theme == 0 ? View.SYSTEM_UI_FLAG_LIGHT_STATUS_BAR : 0);
        root = vertical();
        root.setPadding(dp(16), dp(16), dp(16), dp(8));
        root.setBackgroundColor(canvas);
        root.setFocusableInTouchMode(true);
        setContentView(root);
        cards = null;
        orderScroll = null;
        focusRestore = null;

        LinearLayout header = row();
        TextView title = label(editing ? t("Order editor", "Редактор заказа") : t("Book Orders", "Заказы книг"), 26, ink);
        title.setTypeface(Typeface.DEFAULT, Typeface.BOLD);
        header.addView(title, new LinearLayout.LayoutParams(0, -2, 1));
        if (!selected.isEmpty() || editing) {
            header.addView(button(t("Back", "Назад"), false, () -> { if (editing) leaveEditor(); else showList(); }));
        } else header.addView(button(t("Workspace", "Команда"), false, this::workspace));
        root.addView(header);
        connection = label("", 12, muted);
        root.addView(connection);
        feedback = label("", 13, muted);
        feedback.setPadding(0, dp(5), 0, dp(5));
        root.addView(feedback);
        if (editing) drawEditor();
        else if (!selected.isEmpty()) drawDetails(order(selected));
        else drawList();
        updateStatus();
        rendering = false;
        if (focusRestore != null) {
            rendering = true;
            focusRestore.requestFocus();
            int size = focusRestore.length();
            focusRestore.setSelection(Math.max(0, Math.min(start, size)), Math.max(0, Math.min(end, size)));
            rendering = false;
        }
    }

    private void drawList() {
        TrackedEdit search = input("search", t("Search orders", "Поиск заказов"), query, false, value -> {
            query = value;
            scroll = 0;
            scheduleWrite();
        });
        search.setSingleLine(true);
        root.addView(search);
        LinearLayout filters = row();
        filters.addView(button(new String[]{t("All", "Все"), t("Pending", "В работе"), t("Completed", "Готово")}[filter], false,
                () -> choose(t("Status", "Статус"), new String[]{t("All", "Все"), t("Pending", "В работе"), t("Completed", "Готово")}, filter,
                        value -> { filter = value; scroll = 0; persist(); draw(); })));
        String[] sorts = {t("Newest", "Сначала новые"), t("Oldest", "Сначала старые"), t("Customer", "Покупатель"), t("Amount", "Сумма")};
        filters.addView(button(sorts[sort], false,
                () -> choose(t("Sort by", "Сортировка"), sorts, sort, value -> { sort = value; scroll = 0; persist(); draw(); })));
        filters.addView(button(t("New order", "Новый заказ"), true, () -> openEditor(new JSONObject())));
        root.addView(filters);
        orderScroll = new ScrollView(this);
        orderScroll.setFillViewport(true);
        cards = vertical();
        orderScroll.addView(cards);
        root.addView(orderScroll, new LinearLayout.LayoutParams(-1, 0, 1));
        orderScroll.setOnScrollChangeListener((view, x, y, oldX, oldY) -> {
            if (rendering || y == oldY) return;
            scroll = y;
            scheduleWrite();
        });
        cardsStamp = "";
        updateCards();
    }

    private void updateCards() {
        if (cards == null) return;
        JSONArray visible = array("visible");
        String stamp = array("orders").toString() + visible.toString() + snapshot.optBoolean("ready");
        if (stamp.equals(cardsStamp)) return;
        cardsStamp = stamp;
        int restoreScroll = scroll;
        cards.removeAllViews();
        for (int i = 0; i < visible.length(); ++i) {
            JSONObject item = order(visible.optJSONObject(i).optString("id"));
            LinearLayout card = vertical();
            card.setBackground(background(paper, border, 14));
            card.setPadding(dp(14), dp(13), dp(14), dp(11));
            LinearLayout first = row();
            TextView name = label(item.optString("customer"), 17, ink);
            name.setTypeface(Typeface.DEFAULT, Typeface.BOLD);
            first.addView(name, new LinearLayout.LayoutParams(0, -2, 1));
            first.addView(badge(item.optBoolean("completed")));
            card.addView(first);
            TextView books = label(item.optString("books").replace("\n", " · "), 14, ink);
            books.setMaxLines(2);
            card.addView(books);
            card.addView(label(item.optString("platform") + "   ·   " + amount(item), 13, muted));
            card.setOnClickListener(view -> {
                selected = item.optString("id");
                field = "";
                persist();
                hideKeyboard();
                draw();
            });
            card.setFocusable(true);
            LinearLayout.LayoutParams position = new LinearLayout.LayoutParams(-1, -2);
            position.bottomMargin = dp(9);
            cards.addView(card, position);
        }
        if (visible.length() == 0) cards.addView(label(snapshot.optBoolean("ready")
                ? t("No matching orders", "Нет подходящих заказов") : t("Opening workspace…", "Открываем рабочее пространство…"), 15, muted));
        if (orderScroll != null) {
            ScrollView target = orderScroll;
            target.post(() -> { if (target == orderScroll) target.scrollTo(0, restoreScroll); });
        }
    }

    private void drawDetails(JSONObject item) {
        renderedDetail = item.toString();
        if (!item.has("id")) {
            root.addView(label(t("This order is unavailable", "Заказ недоступен"), 18, muted));
            return;
        }
        LinearLayout body = scrollBody();
        boolean done = item.optBoolean("completed");
        body.addView(label(item.optString("customer"), 23, ink));
        body.addView(badge(done));
        addDetail(body, t("Email", "Почта"), item.optString("email"));
        addDetail(body, t("Books", "Книги"), item.optString("books"));
        addDetail(body, t("Sale", "Продажа"), item.optString("platform") + "   ·   " + amount(item));
        addDetail(body, t("Assigned to", "Ответственный"), item.optString("assignee"));
        addDetail(body, t("Notes", "Примечания"), item.optString("notes"));
        addDetail(body, t("Sales reference", "Номер продажи"), item.optString("reference"));
        addDetail(body, t("Created", "Создан"), item.optString("created"));
        addDetail(body, t("Completed", "Завершён"), item.optString("completedAt"));
        addDetail(body, t("Last changed by", "Последнее изменение"), item.optString("author"));
        addDetail(body, t("Order ID", "ID заказа"), item.optString("id"));
        LinearLayout actions = row();
        actions.addView(button(done ? t("Reopen", "Вернуть в работу") : t("Complete", "Завершить"), true,
                () -> send(COMPLETE, selected, "", "", "", 0, !done, null, null)));
        actions.addView(button(t("Edit", "Изменить"), false, () -> openEditor(item)));
        if (snapshot.optInt("role") == 1) actions.addView(button(t("Delete", "Удалить"), false, () ->
                new AlertDialog.Builder(this).setTitle(t("Delete this order?", "Удалить заказ?"))
                        .setNegativeButton(t("Cancel", "Отмена"), null).setPositiveButton(t("Delete", "Удалить"), (d, w) -> {
                            send(DELETE, selected, "", "", "", 0, false, null, null);
                            showList();
                        }).show()));
        body.addView(actions);
        addHistory(body, selected);
    }

    private void drawEditor() {
        LinearLayout body = scrollBody();
        String[] captions = {"", t("Customer name", "Имя покупателя"), t("Email", "Почта"),
                t("Books, one title per line", "Книги, по одной на строку"), t("Sales platform", "Площадка продажи"),
                t("Amount", "Сумма"), t("Currency", "Валюта"), t("Notes", "Примечания"),
                t("Assigned to", "Ответственный"), t("Sales reference", "Номер продажи")};
        for (int i = 1; i < KEYS.length; ++i) {
            if (i == 9 && snapshot.optInt("version", 2) < 2) break;
            final int index = i;
            body.addView(label(captions[i], 13, muted));
            TrackedEdit editor = input(KEYS[i], captions[i], draft[i], i == 3 || i == 7,
                    value -> { draft[index] = value; scheduleWrite(); });
            if (i == 2) editor.setInputType(InputType.TYPE_CLASS_TEXT | InputType.TYPE_TEXT_VARIATION_EMAIL_ADDRESS);
            body.addView(editor);
        }
        body.addView(button(t("Save order", "Сохранить заказ"), true, this::save));
    }

    private void save() {
        if (saving) return;
        if (draft[1].trim().isEmpty() || !draft[2].matches("[^\\s@]+@[^\\s@]+") || draft[3].trim().isEmpty() ||
                draft[4].trim().isEmpty() || !draft[6].matches("[A-Za-z]{3}")) {
            feedback.setVisibility(View.VISIBLE);
            feedback.setText(t("Enter a buyer, email, books, sales platform and three-letter currency.",
                    "Укажите покупателя, почту, книги, площадку и трёхбуквенный код валюты."));
            return;
        }
        try {
            BigDecimal amount = new BigDecimal(draft[5].trim().replace(',', '.'));
            if (!draft[5].trim().matches("[0-9]+([.,][0-9]{1,2})?") || amount.signum() < 0) throw new ArithmeticException();
            amount.movePointRight(2).longValueExact();
        } catch (ArithmeticException | NumberFormatException invalid) {
            feedback.setVisibility(View.VISIBLE);
            feedback.setText(t("Enter a valid amount", "Укажите корректную сумму"));
            return;
        }
        draft[6] = draft[6].toUpperCase(Locale.ROOT);
        boolean existing = !draft[0].isEmpty();
        persist();
        saving = true;
        hideKeyboard();
        send(existing ? EDIT : CREATE, draft[0], "", "", "", 0, false, draft, before);
    }

    private void openEditor(JSONObject item) {
        if (!restored) return;
        selected = item.optString("id");
        draft = fields(item);
        before = draft.clone();
        editing = true;
        field = "";
        start = end = 0;
        persist();
        hideKeyboard();
        draw();
    }

    private void leaveEditor() {
        editing = false;
        saving = false;
        draft = fields(new JSONObject());
        field = "";
        persist();
        hideKeyboard();
        draw();
    }

    private void showList() {
        selected = "";
        field = "";
        persist();
        draw();
    }

    private void workspace() {
        if (!restored) return;
        LinearLayout body = vertical();
        body.setPadding(dp(18), dp(8), dp(18), dp(16));
        String endpoint = snapshot.optString("endpoint");
        TextView address = label(endpoint.isEmpty() ? t("Waiting for Æthernet identity", "Ожидаем идентификатор Æthernet") : endpoint, 14, ink);
        address.setTextIsSelectable(true);
        body.addView(address);
        body.addView(button(t("Copy my ID", "Копировать мой ID"), false, () -> copy(endpoint)));
        JSONArray members = array("members");
        for (int i = 0; i < members.length(); ++i) {
            JSONObject member = members.optJSONObject(i);
            body.addView(label(member.optString("name") + "  ·  " + role(member.optInt("role")), 14, ink));
        }
        ScrollView display = new ScrollView(this);
        display.setBackgroundColor(paper);
        display.addView(body);
        AlertDialog dialog = new AlertDialog.Builder(this).setTitle(t("Workspace", "Рабочее пространство"))
                .setView(display).setNegativeButton(t("Close", "Закрыть"), null).create();
        if (snapshot.optBoolean("canInvite")) body.addView(button(t("Invite participant", "Пригласить участника"), true, this::invite));
        if (!snapshot.optString("invite").isEmpty()) {
            body.addView(button(t("Copy invitation", "Копировать приглашение"), false, () -> copy(snapshot.optString("invite"))));
        }
        body.addView(button(t("Join workspace", "Войти в пространство"), false, this::join));
        body.addView(button(t("History", "История"), false, () -> historyDialog(false)));
        body.addView(button(t("Manager inbox", "Входящие менеджера"), false, () -> historyDialog(true)));
        body.addView(button(t("Load 30 demo orders", "Загрузить 30 демозаказов"), false, () -> {
            send(DEMO, "", "", "", "", 0, false, null, null); dialog.dismiss();
        }));
        body.addView(button(theme == 0 ? t("Dark theme", "Тёмная тема") : t("Light theme", "Светлая тема"), false, () -> {
            theme = 1 - theme; persist(); dialog.dismiss(); draw();
        }));
        body.addView(button(language == 0 ? "Русский" : "English", false, () -> {
            language = 1 - language; persist(); dialog.dismiss(); draw();
        }));
        dialog.show();
    }

    private void invite() {
        LinearLayout body = vertical();
        EditText endpoint = dialogInput(t("Participant ID", "ID участника"));
        EditText name = dialogInput(t("Participant name", "Имя участника"));
        body.addView(endpoint);
        body.addView(name);
        new AlertDialog.Builder(this).setTitle(t("Invite participant", "Пригласить участника")).setView(body)
                .setNegativeButton(t("Cancel", "Отмена"), null)
                .setNeutralButton(t("Employee", "Сотрудник"), (d, w) -> send(INVITE, "", endpoint.getText().toString().trim(), name.getText().toString(), "", 0, false, null, null))
                .setPositiveButton(t("Manager", "Менеджер"), (d, w) -> send(INVITE, "", endpoint.getText().toString().trim(), name.getText().toString(), "", 1, false, null, null)).show();
    }

    private void join() {
        EditText token = dialogInput(t("Paste invitation", "Вставьте приглашение"));
        new AlertDialog.Builder(this).setTitle(t("Join workspace", "Войти в пространство")).setView(token)
                .setNegativeButton(t("Cancel", "Отмена"), null)
                .setPositiveButton(t("Join", "Войти"), (d, w) -> send(JOIN, "", "", "", token.getText().toString().trim(), 0, false, null, null)).show();
    }

    private void useInvite() {
        if (!restored || inviteLink.isEmpty()) return;
        final String token = inviteLink;
        inviteLink = "";
        new AlertDialog.Builder(this).setTitle(t("Join the invited workspace?", "Войти по приглашению?"))
                .setNegativeButton(t("Cancel", "Отмена"), null)
                .setPositiveButton(t("Join", "Войти"), (d, w) -> send(JOIN, "", "", "", token, 0, false, null, null)).show();
    }

    private void historyDialog(boolean inbox) {
        LinearLayout body = vertical();
        body.setPadding(dp(18), dp(14), dp(18), dp(14));
        ScrollView container = new ScrollView(this);
        container.setBackgroundColor(paper);
        container.addView(body);
        AlertDialog dialog = new AlertDialog.Builder(this).setTitle(inbox ? t("Manager inbox", "Входящие менеджера") : t("History", "История"))
                .setView(container).setNegativeButton(t("Close", "Закрыть"), null).create();
        if (inbox) {
            JSONArray notices = array("notices");
            for (int i = 0; i < notices.length(); ++i) {
                JSONObject item = notices.optJSONObject(i);
                body.addView(button(item.optString("customer") + "  ·  " + item.optString("time"), !item.optBoolean("read"), () -> {
                    send(READ, item.optString("id"), "", "", "", 0, false, null, null);
                    selected = item.optString("orderId");
                    persist();
                    dialog.dismiss();
                    draw();
                }));
            }
            if (notices.length() == 0) body.addView(label(t("No completion notices", "Уведомлений пока нет"), 15, muted));
        } else addHistory(body, "");
        dialog.show();
    }

    private void addHistory(LinearLayout body, String orderId) {
        JSONArray history = array("history");
        String[] actions = {t("Created", "Создан"), t("Edited", "Изменён"), t("Completed", "Завершён"),
                t("Reopened", "Возвращён"), t("Deleted", "Удалён"), t("Invited", "Приглашён")};
        for (int i = history.length() - 1; i >= 0; --i) {
            JSONObject item = history.optJSONObject(i);
            if (!orderId.isEmpty() && !orderId.equals(item.optString("id"))) continue;
            addDetail(body, actions[item.optInt("change")] + "  ·  " + item.optString("author"),
                    item.optString("time") + "  " + item.optString("detail"));
        }
    }

    private void send(int action, String id, String endpoint, String name, String invite, int role,
                      boolean completed, String[] values, String[] base) {
        if (session != 0) nCommand(session, action, id, endpoint, name, invite, role, completed, values, base);
    }

    private void scheduleWrite() {
        if (rendering || !restored) return;
        ui.removeCallbacks(preferenceWrite);
        ui.postDelayed(preferenceWrite, 50);
    }

    private void persist() {
        if (session == 0 || !restored || rendering || saving) return;
        ui.removeCallbacks(preferenceWrite);
        nPrefs(session, selected, query, field, filter, sort, theme, language, scroll, start, end, editing, draft);
    }

    private JSONObject order(String id) {
        JSONArray entries = array("orders");
        for (int i = 0; i < entries.length(); ++i) {
            JSONObject entry = entries.optJSONObject(i);
            if (id.equals(entry.optString("id"))) return entry;
        }
        return new JSONObject();
    }

    private JSONArray array(String key) {
        JSONArray result = snapshot.optJSONArray(key);
        return result != null ? result : new JSONArray();
    }

    private static String[] fields(JSONObject json) {
        String[] result = new String[KEYS.length];
        for (int i = 0; i < result.length; ++i) result[i] = json.optString(KEYS[i]);
        if (!json.has("id")) { result[5] = "0.00"; result[6] = "USD"; }
        return result;
    }

    private void updateStatus() {
        connection.setText((snapshot.optBoolean("online") ? t("Æthernet connected", "Æthernet подключён") :
                t("Offline workspace", "Работа офлайн")) + "  ·  " + role(snapshot.optInt("role")));
        String status = snapshot.optString("statusText");
        feedback.setText(status);
        feedback.setVisibility(status.isEmpty() ? View.GONE : View.VISIBLE);
    }

    private String role(int value) { return value == 1 ? t("Manager", "Менеджер") : t("Employee", "Сотрудник"); }
    private String amount(JSONObject order) { return order.optString("amount") + " " + order.optString("currency"); }

    private void copy(String value) {
        if (!value.isEmpty()) getSystemService(ClipboardManager.class).setPrimaryClip(ClipData.newPlainText("Book Orders", value));
    }

    private void hideKeyboard() {
        getSystemService(InputMethodManager.class).hideSoftInputFromWindow(root.getWindowToken(), 0);
    }

    private interface Pick { void accept(int value); }
    private interface Changed { void accept(String value); }

    private void choose(String title, String[] choices, int selected, Pick handler) {
        new AlertDialog.Builder(this).setTitle(title).setSingleChoiceItems(choices, selected, (d, choice) -> {
            d.dismiss(); handler.accept(choice);
        }).show();
    }

    private LinearLayout vertical() {
        LinearLayout body = new LinearLayout(this);
        body.setOrientation(LinearLayout.VERTICAL);
        return body;
    }

    private LinearLayout row() {
        LinearLayout body = new LinearLayout(this);
        body.setGravity(Gravity.CENTER_VERTICAL);
        return body;
    }

    private LinearLayout scrollBody() {
        ScrollView container = new ScrollView(this);
        LinearLayout body = vertical();
        container.addView(body);
        root.addView(container, new LinearLayout.LayoutParams(-1, 0, 1));
        return body;
    }

    private TextView label(String value, int size, int color) {
        TextView text = new TextView(this);
        text.setText(value);
        text.setTextSize(size);
        text.setTextColor(color);
        return text;
    }

    private void addDetail(LinearLayout body, String name, String value) {
        if (value.isEmpty()) return;
        TextView title = label(name, 12, muted);
        title.setPadding(0, dp(8), 0, 0);
        body.addView(title);
        TextView content = label(value, 15, ink);
        content.setTextIsSelectable(true);
        body.addView(content);
    }

    private TextView badge(boolean done) {
        TextView view = label(done ? t("Completed", "Готово") : t("Pending", "В работе"), 12, done ? completedInk : pendingInk);
        view.setPadding(dp(8), dp(4), dp(8), dp(4));
        view.setBackground(background(done ? completedFill : pendingFill, 0, 10));
        return view;
    }

    private Button button(String title, boolean primary, Runnable onClick) {
        Button item = new Button(this);
        item.setText(title);
        item.setAllCaps(false);
        item.setTextColor(primary ? brandText : ink);
        item.setBackgroundTintList(ColorStateList.valueOf(primary ? brand : paper));
        item.setOnClickListener(view -> onClick.run());
        return item;
    }

    private GradientDrawable background(int color, int line, int radius) {
        GradientDrawable background = new GradientDrawable();
        background.setColor(color);
        background.setCornerRadius(dp(radius));
        if (line != 0) background.setStroke(dp(1), line);
        return background;
    }

    private EditText dialogInput(String hint) {
        EditText editor = new EditText(this);
        editor.setHint(hint);
        editor.setSingleLine(true);
        return editor;
    }

    private TrackedEdit input(String key, String hint, String value, boolean multiline, Changed changed) {
        TrackedEdit view = new TrackedEdit();
        view.key = key;
        view.setSingleLine(!multiline);
        if (multiline) view.setMinLines(2);
        view.setHint(hint);
        view.setContentDescription(hint);
        view.setTextColor(ink);
        view.setHintTextColor(muted);
        view.setTextSize(15);
        view.setText(value);
        view.setPadding(dp(10), dp(8), dp(10), dp(8));
        view.setBackground(background(paper, border, 8));
        view.addTextChangedListener(new TextWatcher() {
            @Override public void beforeTextChanged(CharSequence text, int start, int count, int after) {}
            @Override public void onTextChanged(CharSequence text, int start, int before, int count) {
                if (!rendering) changed.accept(text.toString());
            }
            @Override public void afterTextChanged(Editable text) {}
        });
        if (key.equals(field)) focusRestore = view;
        return view;
    }

    private final class TrackedEdit extends EditText {
        String key;
        TrackedEdit() { super(MainActivity.this); }
        @Override protected void onSelectionChanged(int first, int last) {
            super.onSelectionChanged(first, last);
            if (key == null || !hasFocus() || rendering) return;
            field = key;
            start = first;
            end = last;
            scheduleWrite();
        }
    }
}

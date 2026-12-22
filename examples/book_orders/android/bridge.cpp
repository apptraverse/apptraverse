#include "presentation.h"

#include <jni.h>

#include <atomic>
#include <charconv>
#include <type_traits>
#include <utility>

namespace orders = book_orders;

namespace {

struct Bridge {
  Bridge(orders::Options options, JavaVM* vm, jobject owner, jmethodID notify)
      : vm(vm), owner(owner), notify(notify), session(std::move(options), [this] { Publish(); }) {}

  void Publish() {
    if (queued.exchange(true)) return;
    JNIEnv* env = nullptr;
    const bool attached = vm->GetEnv(reinterpret_cast<void**>(&env), JNI_VERSION_1_6) == JNI_OK;
    if (!attached && vm->AttachCurrentThread(&env, nullptr) != JNI_OK) {
      queued = false;
      return;
    }
    env->CallVoidMethod(owner, notify);
    if (!attached) vm->DetachCurrentThread();
  }

  JavaVM* vm;
  jobject owner;
  jmethodID notify;
  std::atomic<bool> queued{false};
  orders::Session session;
};

Bridge& Get(jlong handle) {
  return *reinterpret_cast<Bridge*>(static_cast<std::uintptr_t>(handle));
}

std::string FromJava(JNIEnv* env, jstring value) {
  if (!value) return {};
  auto type = env->FindClass("java/lang/String");
  auto method = env->GetMethodID(type, "getBytes", "(Ljava/lang/String;)[B");
  auto charset = env->NewStringUTF("UTF-8");
  auto bytes = static_cast<jbyteArray>(env->CallObjectMethod(value, method, charset));
  std::string result(static_cast<std::size_t>(env->GetArrayLength(bytes)), '\0');
  env->GetByteArrayRegion(bytes, 0, static_cast<jsize>(result.size()), reinterpret_cast<jbyte*>(result.data()));
  env->DeleteLocalRef(bytes);
  env->DeleteLocalRef(charset);
  env->DeleteLocalRef(type);
  return result;
}

jstring ToJava(JNIEnv* env, std::string_view value) {
  auto type = env->FindClass("java/lang/String");
  auto constructor = env->GetMethodID(type, "<init>", "([BLjava/lang/String;)V");
  auto charset = env->NewStringUTF("UTF-8");
  auto bytes = env->NewByteArray(static_cast<jsize>(value.size()));
  env->SetByteArrayRegion(bytes, 0, static_cast<jsize>(value.size()), reinterpret_cast<jbyte const*>(value.data()));
  auto result = static_cast<jstring>(env->NewObject(type, constructor, bytes, charset));
  env->DeleteLocalRef(bytes);
  env->DeleteLocalRef(charset);
  env->DeleteLocalRef(type);
  return result;
}

void Quote(std::string& out, std::string_view value) {
  out += '"';
  constexpr char hex[] = "0123456789abcdef";
  for (unsigned char ch : value) {
    if (ch == '"' || ch == '\\') out += '\\';
    if (ch < 0x20) {
      out += "\\u00";
      out += hex[ch >> 4];
      out += hex[ch & 15];
    } else {
      out += static_cast<char>(ch);
    }
  }
  out += '"';
}

void Key(std::string& out, std::string_view name) {
  if (out.back() != '{') out += ',';
  Quote(out, name);
  out += ':';
}

template<class T>
void Field(std::string& out, std::string_view name, T const& value) {
  Key(out, name);
  if constexpr (std::is_same_v<T, bool>) out += value ? "true" : "false";
  else if constexpr (std::is_enum_v<T>) out += std::to_string(static_cast<int>(value));
  else if constexpr (std::is_integral_v<T>) out += std::to_string(value);
  else Quote(out, value);
}

template<class T, class Write>
void Array(std::string& out, std::string_view name, T const& items, Write write) {
  Key(out, name);
  out += '[';
  for (auto const& item : items) {
    if (out.back() != '[') out += ',';
    out += '{';
    write(out, item);
    out += '}';
  }
  out += ']';
}

void OrderFields(std::string& out, orders::Order const& order) {
  Field(out, "id", order.id);
  Field(out, "customer", order.customer);
  Field(out, "email", order.email);
  Field(out, "books", orders::JoinBooks(order.books));
  Field(out, "platform", order.platform);
  Field(out, "amount", orders::FormatAmount(order.amountMinor));
  Field(out, "currency", order.currency);
  Field(out, "notes", order.notes);
  Field(out, "assignee", order.assignee);
  Field(out, "reference", order.reference);
  Field(out, "created", orders::FormatDate(order.createdAt));
  Field(out, "completedAt", orders::FormatDate(order.completedAt));
  Field(out, "author", order.lastAuthor);
  Field(out, "completed", order.completed);
}

std::string Snapshot(orders::View const& view) {
  std::string out{"{"};
  Field(out, "ready", view.ready);
  Field(out, "online", view.online);
  Field(out, "status", view.status);
  Field(out, "statusText", orders::StatusText(view.preferences.language, view.status));
  Field(out, "endpoint", view.endpoint);
  Field(out, "invite", view.invite);
  Field(out, "role", view.role);
  Field(out, "canInvite", view.canInvite);
  Field(out, "joined", view.joined);
  Field(out, "version", view.version);
  Field(out, "workspace", view.workspace);
  Array(out, "orders", view.orders, OrderFields);
  Array(out, "visible", orders::VisibleOrders(view), [](auto& json, auto order) { Field(json, "id", order->id); });
  Array(out, "history", view.history, [](auto& json, auto const& event) {
    Field(json, "id", event.orderId);
    Field(json, "author", event.author);
    Field(json, "time", orders::FormatDate(event.time));
    Field(json, "detail", event.detail);
    Field(json, "change", event.change);
  });
  Array(out, "notices", view.notices, [](auto& json, auto const& notice) {
    Field(json, "id", notice.id);
    Field(json, "orderId", notice.orderId);
    Field(json, "customer", notice.customer);
    Field(json, "author", notice.author);
    Field(json, "time", orders::FormatDate(notice.time));
    Field(json, "read", notice.read);
  });
  Array(out, "members", view.members, [](auto& json, auto const& member) {
    Field(json, "name", member.name);
    Field(json, "endpoint", member.endpoint);
    Field(json, "role", member.role);
  });
  auto const& p = view.preferences;
  Key(out, "prefs");
  out += '{';
  Field(out, "selected", p.selected);
  Field(out, "search", p.search);
  Field(out, "field", p.field);
  Field(out, "filter", p.filter);
  Field(out, "sort", p.sort);
  Field(out, "theme", p.theme);
  Field(out, "language", p.language);
  Field(out, "scroll", p.scroll);
  Field(out, "start", p.selectionStart);
  Field(out, "end", p.selectionEnd);
  Field(out, "editing", p.editing);
  Key(out, "draft");
  out += '{';
  OrderFields(out, p.draft);
  out += "}}}";
  return out;
}

std::vector<std::string> ReadArray(JNIEnv* env, jobjectArray input) {
  std::vector<std::string> fields;
  if (!input) return fields;
  const auto length = env->GetArrayLength(input);
  fields.reserve(length);
  for (jsize i = 0; i < length; ++i) {
    auto item = static_cast<jstring>(env->GetObjectArrayElement(input, i));
    fields.push_back(FromJava(env, item));
    env->DeleteLocalRef(item);
  }
  return fields;
}

orders::Order ReadOrder(std::vector<std::string> const& fields) {
  orders::Order order;
  if (fields.size() != 10) return order;
  order.id = fields[0];
  order.customer = fields[1];
  order.email = fields[2];
  order.books = orders::SplitBooks(fields[3]);
  order.platform = fields[4];
  if (!orders::ParseAmount(fields[5], order.amountMinor)) order.amountMinor = -1;
  order.currency = fields[6];
  order.notes = fields[7];
  order.assignee = fields[8];
  order.reference = fields[9];
  return order;
}

}  // namespace

extern "C" JNIEXPORT jlong JNICALL
Java_app_bookorders_nativeapp_MainActivity_nOpen(JNIEnv* env, jobject activity, jstring path, jboolean russian) {
  JavaVM* vm = nullptr;
  if (env->GetJavaVM(&vm) != JNI_OK) return 0;
  auto type = env->GetObjectClass(activity);
  auto notify = env->GetMethodID(type, "onNativeChanged", "()V");
  env->DeleteLocalRef(type);
  if (!notify) return 0;
  orders::Options options;
  options.profile = FromJava(env, path);
  options.language = russian ? orders::Language::Russian : orders::Language::English;
  auto* bridge = new Bridge(std::move(options), vm, env->NewGlobalRef(activity), notify);
  return static_cast<jlong>(reinterpret_cast<std::uintptr_t>(bridge));
}

extern "C" JNIEXPORT void JNICALL
Java_app_bookorders_nativeapp_MainActivity_nClose(JNIEnv* env, jobject, jlong handle) {
  auto& bridge = Get(handle);
  bridge.session.Stop();
  env->DeleteGlobalRef(bridge.owner);
  delete &bridge;
}

extern "C" JNIEXPORT jstring JNICALL
Java_app_bookorders_nativeapp_MainActivity_nView(JNIEnv* env, jobject, jlong handle) {
  auto& bridge = Get(handle);
  bridge.queued = false;
  return ToJava(env, Snapshot(bridge.session.GetView()));
}

extern "C" JNIEXPORT void JNICALL
Java_app_bookorders_nativeapp_MainActivity_nCommand(JNIEnv* env, jobject, jlong handle, jint action,
    jstring id, jstring endpoint, jstring name, jstring invite, jint role, jboolean completed,
    jobjectArray fields, jobjectArray before) {
  orders::Command command;
  command.action = static_cast<orders::Action>(action);
  command.id = FromJava(env, id);
  command.endpoint = FromJava(env, endpoint);
  command.name = FromJava(env, name);
  command.invite = FromJava(env, invite);
  command.role = static_cast<orders::Role>(role);
  command.completed = completed;
  command.order = ReadOrder(ReadArray(env, fields));
  command.before = ReadOrder(ReadArray(env, before));
  Get(handle).session.Submit(std::move(command));
}

extern "C" JNIEXPORT void JNICALL
Java_app_bookorders_nativeapp_MainActivity_nPrefs(JNIEnv* env, jobject, jlong handle, jstring selected,
    jstring search, jstring field, jint filter, jint sort, jint theme, jint language,
    jint scroll, jint start, jint end, jboolean editing, jobjectArray draft) {
  orders::Preferences prefs;
  prefs.selected = FromJava(env, selected);
  prefs.search = FromJava(env, search);
  prefs.field = FromJava(env, field);
  prefs.filter = static_cast<orders::Filter>(filter);
  prefs.sort = static_cast<orders::Sort>(sort);
  prefs.theme = static_cast<orders::Theme>(theme);
  prefs.language = static_cast<orders::Language>(language);
  prefs.scroll = scroll;
  prefs.selectionStart = start;
  prefs.selectionEnd = end;
  prefs.editing = editing;
  prefs.draft = ReadOrder(ReadArray(env, draft));
  Get(handle).session.SavePreferences(std::move(prefs));
}

#import "BookOrdersBridge.h"

#include "presentation.h"
#include "session.h"
#include <utility>

namespace {

NSString *Text(std::string const &value) {
  return [[NSString alloc] initWithBytes:value.data()
                                length:value.size()
                              encoding:NSUTF8StringEncoding] ?: @"";
}

std::string Text(id value) {
  if (![value isKindOfClass:NSString.class]) return {};
  NSData *data = [value dataUsingEncoding:NSUTF8StringEncoding];
  if (data.length == 0) return {};
  return {static_cast<char const *>(data.bytes), data.length};
}

NSDictionary *OrderFields(book_orders::Order const &order) {
  NSMutableArray *books = [NSMutableArray arrayWithCapacity:order.books.size()];
  for (auto const &book : order.books) [books addObject:Text(book)];
  return @{@"id":Text(order.id), @"customer":Text(order.customer),
           @"email":Text(order.email), @"books":books,
           @"platform":Text(order.platform), @"currency":Text(order.currency),
           @"notes":Text(order.notes), @"assignee":Text(order.assignee),
           @"lastAuthor":Text(order.lastAuthor), @"amountMinor":@(order.amountMinor),
           @"createdAt":@(order.createdAt), @"completedAt":@(order.completedAt),
           @"completed":@(order.completed), @"reference":Text(order.reference)};
}

book_orders::Order ReadOrder(NSDictionary *fields) {
  book_orders::Order order;
  order.id = Text(fields[@"id"]);
  order.customer = Text(fields[@"customer"]);
  order.email = Text(fields[@"email"]);
  for (id book in fields[@"books"]) order.books.push_back(Text(book));
  order.platform = Text(fields[@"platform"]);
  order.currency = Text(fields[@"currency"]);
  order.notes = Text(fields[@"notes"]);
  order.assignee = Text(fields[@"assignee"]);
  order.lastAuthor = Text(fields[@"lastAuthor"]);
  order.amountMinor = [fields[@"amountMinor"] longLongValue];
  order.createdAt = [fields[@"createdAt"] longLongValue];
  order.completedAt = [fields[@"completedAt"] longLongValue];
  order.completed = [fields[@"completed"] boolValue];
  order.reference = Text(fields[@"reference"]);
  return order;
}

NSDictionary *PreferenceFields(book_orders::Preferences const &settings) {
  return @{@"selected":Text(settings.selected), @"search":Text(settings.search),
           @"field":Text(settings.field), @"filter":@(static_cast<int>(settings.filter)),
           @"sort":@(static_cast<int>(settings.sort)), @"theme":@(static_cast<int>(settings.theme)),
           @"language":@(static_cast<int>(settings.language)), @"scroll":@(settings.scroll),
           @"selectionStart":@(settings.selectionStart), @"selectionEnd":@(settings.selectionEnd),
           @"editing":@(settings.editing), @"draft":OrderFields(settings.draft)};
}

}  // namespace

@implementation ATBookOrdersBridge {
  std::unique_ptr<book_orders::Session> _session;
  void (^_changed)(void);
}

- (instancetype)initWithProfile:(NSString *)profile name:(NSString *)name
                         online:(BOOL)online version:(NSInteger)version
                        changed:(void (^)(void))changed {
  if ((self = [super init])) {
    _changed = [changed copy];
    book_orders::Options options;
    options.profile = std::filesystem::path(profile.fileSystemRepresentation);
    options.name = Text(name);
    options.version = static_cast<int>(version);
    options.network = online;
    __weak ATBookOrdersBridge *weakSelf = self;
    _session = std::make_unique<book_orders::Session>(std::move(options), [weakSelf] {
      dispatch_async(dispatch_get_main_queue(), ^{
        ATBookOrdersBridge *bridge = weakSelf;
        if (bridge && bridge->_session) bridge->_changed();
      });
    });
  }
  return self;
}

- (NSDictionary<NSString *, id> *)snapshot {
  if (!_session) return @{};
  auto value = _session->GetView();
  NSMutableArray *orders = [NSMutableArray arrayWithCapacity:value.orders.size()];
  NSMutableArray *visibleOrders = [NSMutableArray arrayWithCapacity:value.orders.size()];
  NSMutableArray *history = [NSMutableArray arrayWithCapacity:value.history.size()];
  NSMutableArray *notices = [NSMutableArray arrayWithCapacity:value.notices.size()];
  NSMutableArray *members = [NSMutableArray arrayWithCapacity:value.members.size()];
  for (auto const &order : value.orders) [orders addObject:OrderFields(order)];
  for (auto const &order : book_orders::VisibleOrders(value)) {
    [visibleOrders addObject:OrderFields(*order)];
  }
  for (auto const &entry : value.history) {
    [history addObject:@{@"id":Text(entry.orderId), @"author":Text(entry.author),
                         @"detail":Text(entry.detail), @"time":@(entry.time),
                         @"change":@(static_cast<int>(entry.change))}];
  }
  for (auto const &notice : value.notices) {
    [notices addObject:@{@"id":Text(notice.id), @"orderId":Text(notice.orderId),
                         @"customer":Text(notice.customer), @"author":Text(notice.author),
                         @"time":@(notice.time), @"read":@(notice.read)}];
  }
  for (auto const &member : value.members) {
    [members addObject:@{@"endpoint":Text(member.endpoint), @"name":Text(member.name),
                         @"role":@(static_cast<int>(member.role))}];
  }
  return @{@"orders":orders, @"visibleOrders":visibleOrders, @"history":history,
           @"notices":notices, @"members":members, @"invite":Text(value.invite),
           @"preferences":PreferenceFields(value.preferences), @"endpoint":Text(value.endpoint),
           @"workspace":Text(value.workspace), @"owner":Text(value.owner),
           @"status":Text(value.status), @"role":@(static_cast<int>(value.role)),
           @"ready":@(value.ready), @"online":@(value.online), @"joined":@(value.joined),
           @"canInvite":@(value.canInvite), @"version":@(value.version)};
}

- (void)submit:(NSInteger)action fields:(NSDictionary<NSString *, id> *)fields {
  if (!_session) return;
  book_orders::Command request;
  request.action = static_cast<book_orders::Action>(action);
  request.id = Text(fields[@"id"]);
  request.endpoint = Text(fields[@"endpoint"]);
  request.name = Text(fields[@"name"]);
  request.invite = Text(fields[@"invite"]);
  request.role = static_cast<book_orders::Role>([fields[@"role"] intValue]);
  request.completed = [fields[@"completed"] boolValue];
  request.order = ReadOrder(fields[@"order"]);
  request.before = ReadOrder(fields[@"before"]);
  _session->Submit(std::move(request));
}

- (void)savePreferences:(NSDictionary<NSString *, id> *)fields {
  if (!_session) return;
  book_orders::Preferences settings;
  settings.selected = Text(fields[@"selected"]);
  settings.search = Text(fields[@"search"]);
  settings.field = Text(fields[@"field"]);
  settings.filter = static_cast<book_orders::Filter>([fields[@"filter"] intValue]);
  settings.sort = static_cast<book_orders::Sort>([fields[@"sort"] intValue]);
  settings.theme = static_cast<book_orders::Theme>([fields[@"theme"] intValue]);
  settings.language = static_cast<book_orders::Language>([fields[@"language"] intValue]);
  settings.scroll = [fields[@"scroll"] intValue];
  settings.selectionStart = [fields[@"selectionStart"] intValue];
  settings.selectionEnd = [fields[@"selectionEnd"] intValue];
  settings.editing = [fields[@"editing"] boolValue];
  settings.draft = ReadOrder(fields[@"draft"]);
  _session->SavePreferences(std::move(settings));
}

- (NSNumber *)parseAmount:(NSString *)amount {
  std::int64_t minor{};
  return book_orders::ParseAmount(Text(amount), minor) ? @(minor) : nil;
}

- (NSString *)formatAmount:(long long)amount { return Text(book_orders::FormatAmount(amount)); }
- (NSString *)formatDate:(long long)date { return Text(book_orders::FormatDate(date)); }

- (void)stop {
  if (!_session) return;
  _session->Stop();
  _session.reset();
}

- (void)dealloc { [self stop]; }

@end

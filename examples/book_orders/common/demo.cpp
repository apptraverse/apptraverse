#include "model.h"

#include <array>

namespace book_orders::model {

std::vector<StoredOrder> DemoOrders(std::int64_t now, std::string const& author) {
  struct Sample { char const* customer; char const* book; char const* extra; };
  constexpr std::array samples{
    Sample{"Maya Chen", "The Atlas of Quiet Harbors", "Paper Lantern Season"},
    Sample{"Owen Mitchell", "A Month of Mountain Weather", ""},
    Sample{"Sofia Alvarez", "The Last Mapmaker of Alder Bay", "A Field Guide to Blue Hours"},
    Sample{"Noah Kowalski", "How to Keep a Small Orchard", ""},
    Sample{"Amara Okafor", "Letters from the Copper Coast", ""},
    Sample{"Leo Nakamura", "The Night Train to Willow Point", "Six Bridges to Morning"},
    Sample{"Ирина Волкова", "Дождь над Тихим переулком", ""},
    Sample{"Ella Dubois", "Bread for a Borrowed Kitchen", ""},
    Sample{"Samir Haddad", "Small Gardens of the Eastern Quarter", ""},
    Sample{"Nora Patel", "The Museum of Unsent Letters", "Thread and Timber"},
    Sample{"Luca Rossi", "The Lighthouse on Sparrow Island", ""},
    Sample{"Zoe Campbell", "When the River Turned Amber", ""},
    Sample{"Антон Орлов", "Часы на северном вокзале", "Сад у старого маяка"},
    Sample{"Elliot Park", "Counting Stars from Ferry Decks", ""},
    Sample{"Ava Fischer", "The Glasskeeper's Almanac", ""},
    Sample{"Mateo Silva", "Walking the Juniper Road", "Songs for Empty Stations"},
    Sample{"Freya Jensen", "The Art of Winter Picnics", ""},
    Sample{"Theo Ivanov", "The Three Rivers Archive", ""},
    Sample{"Mina Sato", "A House Built of Afternoon Light", ""},
    Sample{"Чулпан Ахметова", "Лодки в тумане", "Записки с крыши"},
    Sample{"Jules Martin", "Ink on the Northern Tide", ""},
    Sample{"Leila Rahman", "The Midnight Florist", ""},
    Sample{"Isaac Brooks", "A Practical Guide to Borrowed Bicycles", ""},
    Sample{"Elena Petrova", "The Teacup Observatory", "Tramlines and Turnstiles"},
    Sample{"Daniel Mensah", "The Blue Door at Market Cross", ""},
    Sample{"Hana Novak", "Postcards from the Inland Sea", ""},
    Sample{"Renée Laurent", "The Clockmaker's Herbarium", "A Summer in Fig Alley"},
    Sample{"Javier Torres", "The Bell at Briar Crossing", ""},
    Sample{"Alina Weber", "The Rain Library", ""},
    Sample{"Caleb Reed", "Night Shift at the Botanical Garden", "A Pocket Book of Footpaths"},
  };
  constexpr std::array channels{"Bookshop", "Web store", "Marketplace", "In-store"};
  constexpr std::array currencies{"USD", "USD", "EUR", "GBP"};
  constexpr std::array staff{"Nina Holt", "Alex Vale", "Daria Belova", "Emil Rivera"};
  std::vector<StoredOrder> result;
  result.reserve(samples.size());
  for (std::size_t i = 0; i < samples.size(); ++i) {
    auto const& sample = samples[i];
    auto number = std::to_string(1001 + i);
    StoredOrder order{};
    order.id = "DEMO-" + number;
    order.customer = sample.customer;
    order.email = "reader" + number + "@example.test";
    order.books.emplace_back(sample.book);
    if (*sample.extra) order.books.emplace_back(sample.extra);
    order.platform = channels[i % channels.size()];
    order.currency = currencies[i % currencies.size()];
    order.amountMinor = 1490 + 215 * static_cast<std::int64_t>(i % 13) + (*sample.extra ? 900 : 0);
    order.assignee = staff[(i / 3) % staff.size()];
    if (i % 7 == 0) order.notes = "Gift receipt requested";
    if (i % 7 == 4) order.notes = "Hold for combined shipping";
    order.createdAt = now - 86400 - 21600 * static_cast<std::int64_t>(i);
    order.completed = i % 5 == 1 || i % 5 == 3;
    order.completedAt = order.completed ? order.createdAt + 5400 : 0;
    order.lastAuthor = author;
    result.push_back(std::move(order));
  }
  return result;
}

}  // namespace book_orders::model

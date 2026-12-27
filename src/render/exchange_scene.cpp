#include "exchange_scene.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

#include "text.hpp"
#include "toolkit.hpp"

namespace render {
namespace {

constexpr int kMaxCoins = 2400;      // most coins in one mountain ($60,000)
constexpr int kMaxCrates = 48;
constexpr int kMaxFlyingCoins = 12;
constexpr int kMaxRainingCoins = 150;
constexpr int kMaxFlyingCrates = 8;
constexpr float kShowTrade = 2.2f;   // seconds that BUYER and SELLER stay up

constexpr Vector3 kCounter = { 0.0f, 1.25f, 0.7f };   // front of the stall

// The two corners neither trader uses: the lender's vault has the far one to itself
// and the options and futures stalls sit on a diagonal across the near one.
constexpr Vector3 kVault = { -5.0f, 0.0f, -5.0f };
constexpr Vector3 kVaultDoor = { -5.0f, 1.0f, -3.5f };
constexpr Vector3 kDesk = { 3.0f, 0.0f, 5.8f };
constexpr Vector3 kDeskTop = { 3.0f, 1.3f, 6.3f };
constexpr int kMaxTickets = 18;
// The futures stall, with your deposit stacked in front of it.
constexpr Vector3 kExchange = { 6.0f, 0.0f, 2.8f };
constexpr Vector3 kExchangeTop = { 6.0f, 1.3f, 3.3f };
constexpr int kStackHeight = 10;
constexpr int kMaxHeld = 80;   // coins in the deposit stacks ($2,000)
constexpr int kToDeposit = 2;  // a flight's receiver when it is not a trader's pile
constexpr float kAlarm = 1.6f;   // seconds of red flashing after a margin call

// Sam's side mirrors yours through the middle of the island.
Vector3 onSide(int trader, Vector3 p)
{
    return trader == ExchangeScene::kYou ? p : Vector3{ -p.x, p.y, -p.z };
}

// A mountain of coins. It is a grid of columns, and each new coin goes wherever
// keeps the shape a cone: low and near the middle first.
constexpr int kGrid = 13;             // columns along each side
constexpr float kSpacing = 0.70f;     // between columns
constexpr float kRadius = 4.2f;       // of the mountain's foot
constexpr float kCoinHeight = 0.145f;
constexpr Vector3 kMountain = { -5.1f, 0.0f, 4.9f };   // your side

struct CoinSlot
{
    int column;   // row * kGrid + column
    int level;
};

// A small fixed "random" number from 0 to 1, so the heap looks tipped out.
float noise(int a, int b)
{
    const unsigned h = static_cast<unsigned>(a) * 73856093u ^ static_cast<unsigned>(b) * 19349663u;
    return static_cast<float>((h >> 7) % 1000u) / 1000.0f;
}

// The order coins fill the mountain in. Worked out once.
const std::vector<CoinSlot>& coinSlots()
{
    static const std::vector<CoinSlot> slots = [] {
        std::vector<std::pair<float, CoinSlot>> ranked;
        for (int column = 0; column < kGrid * kGrid; ++column)
        {
            const float x = (float)(column % kGrid - kGrid / 2) * kSpacing;
            const float z = (float)(column / kGrid - kGrid / 2) * kSpacing;
            const float away = std::sqrt(x * x + z * z);
            if (away >= kRadius) continue;   // a round base
            for (int level = 0; level < 130; ++level)
            {
                // Dividing by the room left makes every column grow in proportion, so the
                // heap stays a cone with a peak however large it gets.
                const float rank = ((float)level + 4.0f + 2.0f * noise(column, 1)) / (1.0f - away / (kRadius + 0.3f));
                ranked.push_back({ rank, { column, level } });
            }
        }
        std::stable_sort(ranked.begin(), ranked.end(),
                         [](const auto& a, const auto& b) { return a.first < b.first; });
        std::vector<CoinSlot> result;
        for (int i = 0; i < kMaxCoins && i < (int)ranked.size(); ++i) result.push_back(ranked[i].second);
        return result;
    }();
    return slots;
}

Vector3 coinSlot(int trader, int index)
{
    const CoinSlot slot = coinSlots()[std::clamp(index, 0, (int)coinSlots().size() - 1)];
    const float x = (float)(slot.column % kGrid - kGrid / 2) * kSpacing;
    const float z = (float)(slot.column / kGrid - kGrid / 2) * kSpacing;
    return onSide(trader, { kMountain.x + x + 0.07f * (noise(slot.column, slot.level) - 0.5f),
                            0.08f + kCoinHeight * (float)slot.level,
                            kMountain.z + z + 0.07f * (noise(slot.level, slot.column) - 0.5f) });
}

// Height of the tallest column when there are this many coins.
float peakHeight(int coins)
{
    int top = 0;
    for (int i = 0; i < coins && i < (int)coinSlots().size(); ++i) top = std::max(top, coinSlots()[i].level + 1);
    return kCoinHeight * (float)top;
}

// Crates fill a 2x6 row beside the mountain, then stack upward.
Vector3 crateSlot(int trader, int index)
{
    index = std::clamp(index, 0, kMaxCrates - 1);
    return onSide(trader, { -0.45f + 0.85f * (float)(index % 2),
                            0.35f + 0.7f * (float)(index / 12),
                            3.6f + 0.85f * (float)((index / 2) % 6) });
}

// Your option tickets stand in rows of six in front of the desk.
Vector3 ticketSlot(int index)
{
    index = std::clamp(index, 0, kMaxTickets - 1);
    // (rows step forward and up, so the back row does not hide the front one)
    return { 1.2f + 0.72f * (float)(index % 6), 0.45f + 0.9f * (float)(index / 6), 7.6f };
}

// The deposit stands in two rows of four small stacks.
Vector3 heldSlot(int index)
{
    index = std::clamp(index, 0, kMaxHeld - 1);
    const int stack = index / kStackHeight;
    return { 5.15f + 0.56f * (float)(stack % 4), 0.08f + kCoinHeight * (float)(index % kStackHeight),
             4.0f + 0.6f * (float)(stack / 4) };
}

// How much of a trader's cash is shown at the exchange instead of in their pile.
sim::Cents heldOf(const Holdings& h)
{
    return std::clamp<sim::Cents>(h.aside, 0, std::max<sim::Cents>(0, h.cash));
}

// Along an arc from a to b. t runs from 0 to 1.
Vector3 arc(Vector3 a, Vector3 b, float t, float height)
{
    const float eased = t * t * (3.0f - 2.0f * t);
    return { a.x + (b.x - a.x) * eased,
             a.y + (b.y - a.y) * eased + std::sin(t * PI) * height,
             a.z + (b.z - a.z) * eased };
}

}  // namespace

ExchangeScene::ExchangeScene()
{
    shader_ = loadLitShader();
    floors_[0] = loadModel("floor_board.glb", shader_);
    floors_[1] = loadModel("floor_night.glb", shader_);
    markets_[0] = loadModel("market_voxel.glb", shader_);
    markets_[1] = loadModel("market_night.glb", shader_);
    coin_ = loadModel("coin_voxel.glb", shader_);
    crate_ = loadModel("crate_voxel.glb", shader_);
    owed_ = loadModel("crate_owed.glb", shader_);
    vault_ = loadModel("vault.glb", shader_);
    desks_[0] = loadModel("option_desk.glb", shader_);
    desks_[1] = loadModel("option_desk_night.glb", shader_);
    exchanges_[0] = loadModel("exchange.glb", shader_);
    exchanges_[1] = loadModel("exchange_night.glb", shader_);
    const char* slips[] = { "ticket_call.glb", "ticket_put.glb", "ticket_sold_call.glb", "ticket_sold_put.glb" };
    for (int i = 0; i < 4; ++i) tickets_[i] = loadModel(slips[i], shader_);
}

ExchangeScene::~ExchangeScene()
{
    for (Model* model : { &floors_[0], &floors_[1], &markets_[0], &markets_[1], &coin_, &crate_, &owed_, &vault_, &desks_[0], &desks_[1],
                          &exchanges_[0], &exchanges_[1],
                          &tickets_[0], &tickets_[1], &tickets_[2], &tickets_[3] })
    {
        UnloadModel(*model);
    }
    UnloadShader(shader_);
}

void ExchangeScene::setTheme(int theme)
{
    theme_ = std::clamp(theme, 0, kThemes - 1);
}

void ExchangeScene::drawBackground() const
{
    const int width = GetScreenWidth();
    const int height = GetScreenHeight();
    constexpr Color top[kThemes] = { { 255, 226, 196, 255 }, { 13, 11, 36, 255 } };
    constexpr Color bottom[kThemes] = { { 255, 246, 226, 255 }, { 68, 42, 96, 255 } };
    DrawRectangleGradientV(0, 0, width, height, top[theme_], bottom[theme_]);

    if (theme_ == 1)   // square stars, scattered the same way every frame
    {
        for (int i = 0; i < 90; ++i)
        {
            const int x = (i * 7919 + 131) % std::max(1, width);
            const int y = (i * 3571 + 17) % std::max(1, height * 2 / 3);
            const int size = i % 7 == 0 ? 4 : 2;
            DrawRectangle(x, y, size, size, Fade(RAYWHITE, i % 3 == 0 ? 0.9f : 0.45f));
        }
    }
}

float ExchangeScene::mountainHeight(sim::Cents cash)
{
    return peakHeight(std::min(coinsFor(cash), kMaxCoins));
}

ExchangeScene::Stall ExchangeScene::stallAt(Ray ray)
{
    // A box round each stall, tall enough to take in its name tag.
    const auto hits = [&](Vector3 at) {
        return GetRayCollisionBox(ray, { { at.x - 1.3f, 0.0f, at.z - 0.6f }, { at.x + 1.3f, 3.4f, at.z + 0.6f } }).hit;
    };
    if (hits(kDesk)) return Stall::Options;
    if (hits(kExchange)) return Stall::Futures;
    return Stall::None;
}

void ExchangeScene::onTrade(const Trade& t)
{
    const int seller = 1 - t.buyer;

    // Coins: buyer -> market -> seller.
    const int coins = std::clamp(coinsFor(t.total), 1, kMaxFlyingCoins);
    for (int i = 0; i < coins; ++i)
    {
        flights_.push_back({ Item::Coin, coinSlot(t.buyer, coinsFor(t.buyerAfter.cash) + i),
                             coinSlot(seller, coinsFor(t.sellerAfter.cash) - coins + i),
                             0.06f * (float)i, 1.4f, seller, true, t.sellerGain > 0 });
    }

    // Crates: seller -> market -> buyer, a little later so the two streams cross.
    // Borrowed ones start at the vault; ones being returned end there.
    const auto owedBy = [](std::int64_t shares) { return shares < 0 ? (int)-shares : 0; };
    const int borrowed = std::min(t.quantity, owedBy(t.sellerAfter.shares));
    const int returned = std::min(t.quantity, owedBy(t.buyerAfter.shares - t.quantity));
    const int crates = std::min(t.quantity, kMaxFlyingCrates);
    for (int i = 0; i < crates; ++i)
    {
        // The seller's own crates leave first, then borrowed ones.
        const bool fromVault = i >= crates - borrowed;   // only some are drawn
        const bool toVault = i < returned;
        const int held = (int)std::max<std::int64_t>(t.sellerAfter.shares, 0);
        const int kept = std::min(t.quantity - returned, crates);
        const Vector3 from = fromVault ? kVaultDoor : crateSlot(seller, held + i);
        const Vector3 to = toVault ? kVaultDoor
            : crateSlot(t.buyer, (int)t.buyerAfter.shares - kept + std::max(0, i - returned));
        flights_.push_back({ Item::Crate, from, to, 0.3f + 0.08f * (float)i, 1.4f,
                             toVault ? -1 : t.buyer, true });
    }

    popups_.push_back({ t.buyer, "Paid " + sim::formatDollars(t.total), DARKBLUE });
    const auto result = [this](int trader, sim::Cents gain) {
        if (gain > 0) popups_.push_back({ trader, "+" + sim::formatDollars(gain) + " gain!", DARKGREEN });
        else if (gain < 0) popups_.push_back({ trader, sim::formatDollars(gain) + " loss", MAROON });
        else popups_.push_back({ trader, "Broke even", DARKGRAY });
    };
    if (borrowed > 0) popups_.push_back({ seller, "Borrowed " + std::to_string(borrowed), MAROON });
    // Selling only borrowed shares is not a gain or a loss yet.
    if (borrowed < t.quantity) result(seller, t.sellerGain);
    if (returned > 0)
    {
        popups_.push_back({ t.buyer, "Returned " + std::to_string(returned), DARKPURPLE });
        result(t.buyer, t.buyerGain);
    }
    buyer_ = t.buyer;
    tradeAge_ = 0.0f;
}

ExchangeScene::Item ExchangeScene::itemFor(Ticket ticket)
{
    if (ticket.written) return ticket.call ? Item::SoldCall : Item::SoldPut;
    return ticket.call ? Item::Call : Item::Put;
}

void ExchangeScene::onForcedCover(const ForcedCover& call)
{
    // The money leaves your mountain: for shares to the vault, for options to the desk.
    const int left = std::max(0, coinsFor(call.after.cash));
    int next = left;
    const auto pay = [&](sim::Cents total, Vector3 to) {
        const int coins = std::clamp(coinsFor(total), 1, kMaxRainingCoins / 3);
        for (int i = 0; i < coins; ++i)
        {
            flights_.push_back({ Item::Coin, coinSlot(call.trader, next++), to,
                                 0.02f * (float)i, 1.4f, -1, true });
        }
    };
    popups_.clear();   // nothing should hide this
    popups_.push_back({ call.trader, "MARGIN CALL!", RED });
    if (call.quantity > 0)
    {
        pay(call.total, kVaultDoor);
        for (int i = 0; i < std::min(call.quantity, kMaxFlyingCrates); ++i)
        {
            flights_.push_back({ Item::Owed, crateSlot(call.trader, i), kVaultDoor,
                                 0.3f + 0.08f * (float)i, 1.4f, -1, true });
        }
        popups_.push_back({ call.trader, "Bought back " + std::to_string(call.quantity) + " for "
                                             + sim::formatDollars(call.total), MAROON });
    }
    if (!call.boughtBack.empty())
    {
        pay(call.optionTotal, kDeskTop);
        for (int i = 0; i < (int)call.boughtBack.size() && i < kMaxTickets; ++i)
        {
            flights_.push_back({ itemFor(call.boughtBack[i]), ticketSlot((int)call.after.tickets.size() + i),
                                 kDeskTop, 0.05f * (float)i, 1.2f, -1, false, false, 0.0f, 2.0f });
        }
        popups_.push_back({ call.trader, "Options closed for " + sim::formatDollars(call.optionTotal), MAROON });
    }
    if (call.futures > 0)
    {
        const int held = std::min(coinsFor(call.released), kMaxHeld);
        for (int i = 0; i < held; ++i)
        {
            flights_.push_back({ Item::Coin, heldSlot(i), coinSlot(call.trader, left - held + i), 0.02f * (float)i,
                                 1.2f, call.trader, false, false, 0.0f, 3.0f });
        }
        popups_.push_back({ call.trader, std::to_string(call.futures) + (call.futures > 1 ? " futures" : " future")
                                             + " closed", MAROON });
    }
    if (call.gain < 0) popups_.push_back({ call.trader, sim::formatDollars(call.gain) + " loss", MAROON });
    buyer_ = -1;
    alarm_ = kAlarm;
}

void ExchangeScene::onOption(const OptionNews& news)
{
    const int held = (int)news.after.tickets.size();
    const int count = std::min((int)news.tickets.size(), kMaxTickets);
    for (int i = 0; i < count; ++i)
    {
        const float delay = 0.07f * (float)i;
        const Item item = itemFor(news.tickets[i]);
        if (news.arriving)
        {
            flights_.push_back({ item, kDeskTop, ticketSlot(held - count + i), delay, 0.8f, kYou,
                                 false, false, 0.0f, 1.5f });
        }
        else
        {
            flights_.push_back({ item, ticketSlot(held + i), kDeskTop, delay, 0.8f, -1,
                                 false, false, 0.0f, 1.5f });
        }
    }

    // Coins between the desk and your mountain.
    const int coins = news.money == 0 ? 0
        : std::clamp(coinsFor(std::abs(news.money)), 1, kMaxRainingCoins / 3);
    const int mine = std::max(0, coinsFor(news.after.cash));
    for (int i = 0; i < coins; ++i)
    {
        const float delay = 0.025f * (float)i;
        if (news.money > 0)
        {
            flights_.push_back({ Item::Coin, kDeskTop, coinSlot(kYou, mine - coins + i), delay, 1.1f, kYou,
                                 false, true, 0.0f, 3.0f });
        }
        else
        {
            flights_.push_back({ Item::Coin, coinSlot(kYou, mine + i), kDeskTop, delay, 1.1f, -1,
                                 false, false, 0.0f, 3.0f });
        }
    }
    popups_.push_back({ kYou, news.message, news.money > 0 ? DARKGREEN : news.money < 0 ? DARKBLUE : DARKGRAY });
}

void ExchangeScene::onFutures(const FuturesNews& news)
{
    const sim::Cents held = heldOf(news.after);
    const int mine = std::max(0, coinsFor(news.after.cash - held));   // coins left in your pile
    const auto coinCount = [](sim::Cents amount, int most) {
        return amount == 0 ? 0 : std::clamp(coinsFor(std::abs(amount)), 1, most);
    };

    // The day's payment, between the exchange and your pile.
    const int paid = coinCount(news.money, 30);
    for (int i = 0; i < paid; ++i)
    {
        const float delay = 0.02f * (float)i;
        if (news.money > 0)
        {
            flights_.push_back({ Item::Coin, kExchangeTop, coinSlot(kYou, mine - paid + i), delay, 0.8f, kYou,
                                 false, true, 0.0f, 3.0f });
        }
        else
        {
            flights_.push_back({ Item::Coin, coinSlot(kYou, mine + i), kExchangeTop, delay, 0.8f, -1,
                                 false, false, 0.0f, 3.0f });
        }
    }

    // The deposit, from your pile to the stacks or back.
    const int moved = coinCount(news.aside, 40);
    const int stacked = std::min(coinsFor(held), kMaxHeld);
    for (int i = 0; i < moved; ++i)
    {
        const float delay = 0.02f * (float)i;
        if (news.aside > 0)
        {
            flights_.push_back({ Item::Coin, coinSlot(kYou, mine + i), heldSlot(stacked - moved + i), delay, 0.9f,
                                 kToDeposit, false, false, 0.0f, 2.5f });
        }
        else
        {
            flights_.push_back({ Item::Coin, heldSlot(stacked + i), coinSlot(kYou, mine - moved + i), delay, 0.9f,
                                 kYou, false, false, 0.0f, 2.5f });
        }
    }

    if (news.daily) std::erase_if(popups_, [](const Popup& p) { return p.daily; });
    const Color color = news.money > 0 ? DARKGREEN : news.money < 0 ? MAROON : DARKBLUE;
    popups_.push_back({ kYou, news.message, color, 0, 0.0f, news.daily });
}

void ExchangeScene::onDeposit(int trader, sim::Cents amount, sim::Cents cashAfter)
{
    const int count = std::min(coinsFor(amount), kMaxRainingCoins);
    for (int i = 0; i < count; ++i)
    {
        const Vector3 to = coinSlot(trader, coinsFor(cashAfter) - count + i);
        flights_.push_back({ Item::Coin, { to.x, to.y + 6.0f, to.z }, to,
                             0.007f * (float)i, 0.5f, trader, false });
    }
    // Adding again while the message is up adds to it, instead of piling messages.
    for (Popup& p : popups_)
    {
        if (p.trader == trader && p.added > 0 && p.age < 1.0f)
        {
            p.added += amount;
            p.text = "+" + sim::formatDollars(p.added) + " added";
            p.age = 0.0f;
            return;
        }
    }
    popups_.push_back({ trader, "+" + sim::formatDollars(amount) + " added", DARKBLUE, amount });
}

void ExchangeScene::reset()
{
    flights_.clear();
    popups_.clear();
    buyer_ = -1;
    alarm_ = 0.0f;
}

void ExchangeScene::update(float seconds)
{
    for (Flight& flight : flights_) flight.age += seconds;
    for (Popup& popup : popups_) popup.age += seconds;
    std::erase_if(flights_, [](const Flight& f) { return f.age >= f.delay + f.duration; });
    std::erase_if(popups_, [](const Popup& p) { return p.age >= kShowTrade; });

    alarm_ = std::max(0.0f, alarm_ - seconds);
    tradeAge_ += seconds;
    if (tradeAge_ >= kShowTrade) buyer_ = -1;
}

int ExchangeScene::incoming(Item item, int trader) const
{
    return static_cast<int>(std::count_if(flights_.begin(), flights_.end(),
        [item, trader](const Flight& f) { return f.receiver == trader && f.item == item; }));
}

void ExchangeScene::drawItem(Item item, Vector3 position, float spin) const
{
    const Model* models[] = { &coin_, &crate_, &owed_, &tickets_[0], &tickets_[1], &tickets_[2], &tickets_[3] };
    const Model& model = *models[static_cast<int>(item)];
    DrawModelEx(model, position, { 1.0f, 0.0f, 0.0f }, spin, { 1.0f, 1.0f, 1.0f }, WHITE);
}

void ExchangeScene::draw3D(const Holdings (&traders)[2]) const
{
    DrawModel(floors_[theme_], { 0.0f, 0.0f, 0.0f }, 1.0f, WHITE);
    DrawModel(markets_[theme_], { 0.0f, 0.0f, 0.0f }, 1.0f, WHITE);
    DrawModel(vault_, kVault, 1.0f, WHITE);
    DrawModel(desks_[theme_], kDesk, 1.0f, WHITE);
    DrawModel(exchanges_[theme_], kExchange, 1.0f, WHITE);
    const sim::Cents held = heldOf(traders[kYou]);
    // Coins still on their way to the deposit are not stacked yet.
    const int stacked = std::min(coinsFor(held), kMaxHeld) - incoming(Item::Coin, kToDeposit);
    for (int i = 0; i < stacked; ++i) drawItem(Item::Coin, heldSlot(i), 0.0f);

    // Your options, apart from any still on their way.
    const std::vector<Ticket>& tickets = traders[kYou].tickets;
    const int coming = incoming(Item::Call, kYou) + incoming(Item::Put, kYou)
                       + incoming(Item::SoldCall, kYou) + incoming(Item::SoldPut, kYou);
    for (int i = 0; i < std::min((int)tickets.size() - coming, kMaxTickets); ++i)
    {
        drawItem(itemFor(tickets[i]), ticketSlot(i), 0.0f);
    }

    for (int trader : { kYou, kSam })
    {
        // Only coins on the surface are drawn; the buried ones can't be seen.
        // The futures deposit is stacked at the exchange instead of in the pile.
        const int coins = std::min(coinsFor(traders[trader].cash - heldOf(traders[trader]))
                                       - incoming(Item::Coin, trader), kMaxCoins);
        int height[kGrid * kGrid] = {};
        for (int i = 0; i < coins; ++i) ++height[coinSlots()[i].column];
        const auto heightAt = [&](int x, int z) {
            return x < 0 || z < 0 || x >= kGrid || z >= kGrid ? 0 : height[z * kGrid + x];
        };
        for (int i = 0; i < coins; ++i)
        {
            const CoinSlot slot = coinSlots()[i];
            const int x = slot.column % kGrid;
            const int z = slot.column / kGrid;
            const bool seen = slot.level == height[slot.column] - 1
                || heightAt(x - 1, z) <= slot.level || heightAt(x + 1, z) <= slot.level
                || heightAt(x, z - 1) <= slot.level || heightAt(x, z + 1) <= slot.level;
            if (seen) drawItem(Item::Coin, coinSlot(trader, i), 0.0f);
        }

        const int crates = std::min((int)traders[trader].shares, kMaxCrates)
                           - incoming(Item::Crate, trader);
        for (int i = 0; i < crates; ++i) drawItem(Item::Crate, crateSlot(trader, i), 0.0f);

        // Owed shares stand where owned ones would, as empty red frames.
        const int owed = (int)std::clamp<std::int64_t>(-traders[trader].shares, 0, kMaxCrates);
        for (int i = 0; i < owed; ++i) drawItem(Item::Owed, crateSlot(trader, i), 0.0f);
    }

    for (const Flight& f : flights_)
    {
        const float t = std::clamp((f.age - f.delay) / f.duration, 0.0f, 1.0f);
        if (t <= 0.0f && !f.viaMarket) continue;   // not yet falling

        Vector3 position;
        if (!f.viaMarket) position = arc(f.from, f.to, t, f.lift);
        else if (t < 0.5f) position = arc(f.from, kCounter, t * 2.0f, 3.2f);
        else position = arc(kCounter, f.to, t * 2.0f - 1.0f, 3.2f);
        drawItem(f.item, position, f.viaMarket ? t * 720.0f : 0.0f);

        if (f.sparkle && t > 0.5f)   // sparkles on the way to a happy seller
        {
            for (int i = 0; i < 3; ++i)
            {
                const float angle = f.age * 9.0f + (float)i * 2.1f;
                DrawCube({ position.x + 0.5f * std::cos(angle),
                           position.y + 0.3f * std::sin(angle * 1.7f),
                           position.z + 0.5f * std::sin(angle) },
                         0.09f, 0.09f, 0.09f, Color{ 190, 255, 120, 255 });
            }
        }
    }
}

void ExchangeScene::drawLabels(const Camera3D& camera, sim::Cents price, sim::Cents lastChange,
                               const Holdings (&traders)[2]) const
{
    // The price tag floating over the market, with an arrow for the last move.
    const Color color = lastChange > 0 ? DARKGREEN : lastChange < 0 ? MAROON : DARKGRAY;
    const std::string priceText = "1 share: " + sim::formatDollars(price);
    Vector2 top = GetWorldToScreen({ 0.0f, 4.5f, 0.0f }, camera);
    top.y = std::max(top.y, 108.0f);   // stay clear of the page's view buttons
    const float width = textWidth(priceText, 30) + 58.0f;
    const float left = top.x - width / 2;
    DrawRectangleRounded({ left, top.y - 24, width, 46 }, 0.6f, 8, Fade(RAYWHITE, 0.95f));
    drawText(priceText, left + 14, top.y - 16, 30, color);

    const float ax = left + width - 24;
    if (lastChange > 0)
    {
        DrawTriangle({ ax, top.y - 10 }, { ax - 10, top.y + 8 }, { ax + 10, top.y + 8 }, color);
    }
    else if (lastChange < 0)
    {
        DrawTriangle({ ax - 10, top.y - 9 }, { ax, top.y + 9 }, { ax + 10, top.y - 9 }, color);
    }

    if (alarm_ > 0.0f)   // a pulsing red frame round the whole view
    {
        const float pulse = 0.5f + 0.5f * std::cos(alarm_ * 12.0f);
        for (int ring = 0; ring < 6; ++ring)
        {
            DrawRectangleLinesEx({ 8.0f * ring, 8.0f * ring, (float)GetScreenWidth() - 16.0f * ring,
                                   (float)GetScreenHeight() - 16.0f * ring },
                                 8.0f, Fade(RED, pulse * alarm_ / kAlarm * (0.6f - 0.09f * ring)));
        }
    }
    drawTag(camera, { kVault.x, 2.9f, kVault.z }, "LENDER", 20, DARKGRAY);
    drawTag(camera, { kDesk.x, 3.0f, kDesk.z }, "OPTIONS", 20, DARKGRAY);
    drawTag(camera, { kExchange.x, 3.1f, kExchange.z }, "FUTURES", 20, DARKGRAY);
    if (traders[kYou].aside > 0)
    {
        drawTag(camera, { 6.1f, 0.2f, 5.3f }, "set aside " + sim::formatDollars(traders[kYou].aside), 18, DARKGRAY);
    }
    if ((int)traders[kYou].tickets.size() > kMaxTickets)
    {
        drawTag(camera, ticketSlot(kMaxTickets - 1),
                "+" + std::to_string((int)traders[kYou].tickets.size() - kMaxTickets) + " options",
                20, DARKGRAY, 30.0f);
    }

    for (int trader : { kYou, kSam })
    {
        std::string name = trader == kYou ? "YOU" : "SAM";
        if (buyer_ >= 0) name += buyer_ == trader ? " - BUYER" : " - SELLER";
        const Vector3 at = onSide(trader, { -8.6f, 0.2f, 8.6f });
        const Vector2 screen = GetWorldToScreen(at, camera);
        // Step below the price tag rather than cover it.
        const bool covers = std::abs(screen.x - top.x) < width / 2 + 40.0f && std::abs(screen.y - top.y) < 50.0f;
        // Each name matches the colour of its side's tiles.
        const Color side[kThemes][2] = { { DARKBLUE, DARKPURPLE }, { DARKGREEN, { 176, 82, 20, 255 } } };
        drawTag(camera, at, name, 22, side[theme_][trader],
                covers ? screen.y - top.y - 52.0f : 0.0f);

        if (traders[trader].shares < 0)
        {
            drawTag(camera, crateSlot(trader, 2), "owes " + std::to_string(-traders[trader].shares),
                    20, MAROON, 34.0f);
        }
        if (traders[trader].cash < 0)
        {
            drawTag(camera, onSide(trader, { kMountain.x, 0.8f, kMountain.z }),
                    "debt " + sim::formatDollars(-traders[trader].cash), 22, RED);
        }

        const int hidden = coinsFor(traders[trader].cash) - kMaxCoins;
        if (hidden > 0)
        {
            drawTag(camera, onSide(trader, { kMountain.x, peakHeight(kMaxCoins) + 0.8f, kMountain.z }),
                    "+" + std::to_string(hidden) + " coins", 20, DARKGRAY);
        }
        if (traders[trader].shares > kMaxCrates)
        {
            drawTag(camera, crateSlot(trader, kMaxCrates - 1),
                    "+" + std::to_string(traders[trader].shares - kMaxCrates) + " shares",
                    20, DARKGRAY, 30.0f);
        }
    }

    // Messages rise and fade above each trader; ones made together stack.
    for (std::size_t i = 0; i < popups_.size(); ++i)
    {
        const Popup& p = popups_[i];
        int below = 0;
        for (std::size_t j = 0; j < i; ++j)
        {
            if (popups_[j].trader == p.trader && popups_[j].age - p.age < 0.05f) ++below;
        }
        // Above the mountain, however tall it has grown.
        const float above = std::max(2.6f, peakHeight(coinsFor(traders[p.trader].cash)) + 1.2f);
        drawTag(camera, onSide(p.trader, { kMountain.x, above, kMountain.z }), p.text, 26,
                Fade(p.color, std::min(1.0f, kShowTrade - p.age)), p.age * 30.0f + 36.0f * (float)below);
    }
}

}  // namespace render

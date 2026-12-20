#include "../src/career/booking.h"
#include "../src/career/itinerary.h"
#include <iostream>

namespace {
using namespace career::booking;
using enum Route;
namespace itinerary = career::itinerary;

void require(bool ok, const char *message) {
    if (!ok)
        throw std::runtime_error(message);
}

template <class Error = std::invalid_argument> void rejects(auto operation, const char *message) {
    try {
        operation();
    } catch (const Error &) {
        return;
    }
    throw std::runtime_error(message);
}

void rehearsal() {
    using enum career::v1::Event;
    constexpr std::array<itinerary::Record, 4> events{
        {{Decision, int(career::Choice::Rehearse)}, {Garage, 80}, {Upgrade, 150}, {Club, 90}}};
    const itinerary::Plan original(events);
    const auto betim = original.choose(itinerary::Transport::Van);
    require(original.balance() == 629 && betim.balance() == 569, "Rehearsal must start from the v1 balance");

    // Sunday opening, then one pedal purchase. The duel pays nothing.
    const Date table(betim.balance() * 100 + 22'000 - 9'000, Referral::Jo);
    require(table.balance() == 69'900 && !table.route() && !table.receipt() && !table.departed(),
            "Unexpected cash at Jo's table");
    const auto signedDate = table.choose(Divinopolis);
    require(signedDate.route() == Divinopolis && !signedDate.departed() &&
                signedDate.balance() == table.balance() && signedDate.choose(Divinopolis) == signedDate,
            "Signing a guarantee moved cash");
    const auto away = signedDate.depart();
    require(away.departed() && !away.receipt() && away.balance() == 61'900 && away.depart() == away,
            "The van was charged twice");
    const auto paid = away.settle();
    require(paid.balance() == 96'900 &&
                paid.receipt() == Receipt{Divinopolis, std::nullopt, 8'000, 35'000, 0, 96'900},
            "Divinopolis cash or receipt mismatch");
    require(paid.receipt().value().result() == 27'000 && paid.choose(Divinopolis).depart().settle() == paid,
            "Replayed guarantee changed the account");
    require(original.chapter() == betim.chapter() && original.balance() == 629 && betim.balance() == 569 &&
                table.balance() == 69'900 && away.balance() == 61'900,
            "A later event changed an earlier projection");
}

void promotion() {
    using enum career::v1::Event;
    constexpr std::array<itinerary::Record, 3> events{
        {{Decision, int(career::Choice::Promote)}, {Garage, 80}, {Club, 90}}};
    const itinerary::Plan original(events);
    const auto betim = original.choose(itinerary::Transport::LeaveWithBeto);
    require(original.balance() == 660 && betim.balance() == 660, "Beto should keep the amp for free");

    // Saturday opening without a promise. The radio appearance is reputation only.
    const Date table(betim.balance() * 100 + 36'000, Referral::Beto);
    const auto away = table.choose(SeteLagoas).depart();
    require(table.balance() == 102'000 && away.balance() == 94'000, "Wrong departure cash");
    const auto small = away.settle(20);
    const auto large = away.settle(150);
    require(small.balance() == 99'000 && small.receipt().value().result() == -3'000,
            "Lost the 20-ticket loss");
    require(large.balance() == 131'500 &&
                large.receipt() == Receipt{SeteLagoas, 150, 8'000, 37'500, 0, 131'500},
            "150 tickets must pay only the band's share");
    require(large.choose(SeteLagoas).depart().settle(150) == large && large.settle(150) == large,
            "Paid attendance was counted twice");
    rejects([&] { (void)large.settle(20); }, "Overwrote a confirmed attendance");
    rejects([&] { (void)large.settle(); }, "Dropped a confirmed attendance");
    require(original.chapter() == betim.chapter() && original.balance() == 660 && large.balance() == 131'500,
            "Changed chapter one or a completed booking");
}

void comparisons() {
    static_assert(quote(Divinopolis) == Terms{8'000, 35'000, 0, 0, 0});
    static_assert(quote(SeteLagoas) == Terms{8'000, 0, 0, 250, 200});
    static_assert(quote(BeloHorizonte) == Terms{0, 28'000, 2'800, 0, 0});
    static_assert(quote(Decline) == Terms{});

    const auto bh = Date(0, Referral::None).choose(BeloHorizonte).depart().settle();
    require(bh.receipt() == Receipt{BeloHorizonte, std::nullopt, 0, 28'000, 2'800, 25'200} &&
                bh.balance() == 25'200 && bh.receipt().value().payout() == 25'200 &&
                bh.choose(BeloHorizonte).depart().settle() == bh,
            "Dario's single-date commission");
    const auto div = Date(bh.balance(), Referral::Jo).choose(Divinopolis).depart().settle();
    require(div.balance() == 52'200 && div.receipt().value().commission == 0,
            "Commission carried to Jo's booking");

    const auto away = Date(8'000, Referral::Beto).choose(SeteLagoas).depart();
    require(away.balance() == 0 && away.depart() == away && !away.receipt(), "Exact van budget");
    for (int n = 0; n <= 200; ++n) {
        const auto sold = away.settle(n);
        const Cents result = sold.receipt().value().result();
        require(sold.receipt().value().payers == n && sold.balance() == n * 250 &&
                    result == n * 250 - 8'000 && sold.settle(n) == sold,
                "Capacity or share calculation drift");
        require((result < 0) == (n < 32) && (result == 0) == (n == 32), "Break-even at 32");
        require((result > bh.receipt().value().result()) == (n >= 133), "BH crossover");
        require((result == div.receipt().value().result()) == (n == 140) &&
                    (result > div.receipt().value().result()) == (n > 140),
                "Divinopolis crossover");
    }
    require(away.settle(133).receipt().value().result() == bh.receipt().value().result() + 50,
            "Half a real at the crossover was rounded away");
}

void choices() {
    for (const auto contact : {Referral::None, Referral::Jo, Referral::Beto}) {
        const Date table(8'000, contact);
        require(table.canChoose(Divinopolis) == (contact == Referral::Jo) &&
                    table.canChoose(SeteLagoas) == (contact == Referral::Beto) &&
                    table.canChoose(BeloHorizonte) && table.canChoose(Decline),
                "Referral mismatch");
        const auto tape = table.choose(Decline);
        require(tape.route() == Decline && tape.choose(Decline) == tape && !tape.receipt() &&
                    !tape.departed() && tape.balance() == table.balance(),
                "Declining booked a paid gig");
        rejects([&] { (void)tape.choose(BeloHorizonte); }, "Reversed a refusal");
        rejects([&] { (void)tape.depart(); }, "Left for a declined gig");
        rejects([&] { (void)tape.settle(); }, "Paid for the tape");

        const Date poor(7'999, contact);
        require(!poor.canChoose(Divinopolis) && !poor.canChoose(SeteLagoas) && poor.canChoose(Decline) &&
                    poor.canChoose(BeloHorizonte),
                "Unfunded route or no fallback");
        rejects([&] { (void)poor.choose(Divinopolis); }, "Overdraft on guarantee");
        rejects([&] { (void)poor.choose(SeteLagoas); }, "Overdraft on gate share");
    }
    rejects([] { (void)Date(9'000, Referral::Beto).choose(Divinopolis); }, "Invented Jo's referral");
    rejects([] { (void)Date(9'000, Referral::Jo).choose(SeteLagoas); }, "Invented Beto's referral");
}

void invalidInputs() {
    rejects([] { (void)Date(-1, Referral::None); }, "Negative opening cash");
    rejects([] { (void)Date(0, Referral(10)); }, "Unknown referral");
    const Date table(10'000, Referral::Beto);
    rejects([&] { (void)table.choose(Route(10)); }, "Unknown offer");
    rejects([&] { (void)table.depart(); }, "Left before signing");
    rejects([&] { (void)table.settle(); }, "Paid before signing");
    const auto signedDate = table.choose(SeteLagoas);
    rejects([&] { (void)signedDate.settle(100); }, "Paid before departure");
    const auto away = signedDate.depart();
    rejects([&] { (void)away.choose(BeloHorizonte); }, "Changed contract after travel");
    rejects([&] { (void)away.settle(); }, "Unknown attendance counted as zero");
    for (int n : {-1, 201, (std::numeric_limits<int>::max)()})
        rejects([&] { (void)away.settle(n); }, "Out-of-range attendance");
    const auto guaranteed = table.choose(BeloHorizonte).depart();
    rejects([&] { (void)guaranteed.settle(0); }, "Attendance supplied on a fixed guarantee");
    const auto cents = Date(8'037, Referral::Beto).choose(SeteLagoas).depart();
    require(cents.balance() == 37 && cents.settle(133).balance() == 33'287,
            "Opening cents were rounded on departure or payment");
    const auto top = (std::numeric_limits<Cents>::max)();
    const auto rich = Date(top, Referral::Beto).choose(SeteLagoas).depart();
    require(rich.settle(32).balance() == top, "Exact maximum balance should fit");
    rejects<std::overflow_error>([&] { (void)rich.settle(33); }, "Gate payment overflow");
    rejects<std::overflow_error>(
        [&] { (void)Date(top, Referral::None).choose(BeloHorizonte).depart().settle(); },
        "Guarantee overflow");
    require(rich.balance() == top - 8'000 && !rich.receipt(), "Failed settlement mutated balance");
}
} // namespace

int main() {
    try {
        rehearsal();
        promotion();
        comparisons();
        choices();
        invalidInputs();
        std::cout << "Booking OK: both v1 balances, 201 gate counts, commissions, retries and refusal\n";
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}

#include "../src/career/contract_timeline.h"
#include "../src/career/contract_archive.h"
#include "betim_trial_fixture.h"
#include <iostream>

namespace {
using namespace career;
using namespace career::betim;
using namespace career::betim::timeline;
using betim_fixture::bytes;
using betim_fixture::check;
using betim_fixture::rejects;
using betim_fixture::TrialFiles;
using booking::Route;
using events::History;
using events::Id;
using festival::Session;

int reopens = 0;
History reopen(const TrialFiles &files, const History &expected) {
    const auto image = bytes(files.target());
    const auto report = migration::Trial(files.ticket).reopen(files.report.slot);
    check(report == files.report, "The trial changed formation or origin");
    const auto loaded = trial::Ledger(files.ticket, report).load();
    check(project(loaded) == project(expected), "The timeline did not survive the ledger round trip");
    check(bytes(files.target()) == image, "Reading the timeline rewrote the ledger");
    ++reopens;
    return loaded;
}

History start(TrialFiles &files) {
    files.prepare(true);
    const auto before = project(legacy::read(files.input()));
    const auto empty = files.open().initialize();
    check(before == project(itinerary::Plan(files.report.events)) && before.documentedShows == 2 &&
              before.balance == 62'900 && empty.balance() == before.balance,
          "The imported chapter lost a show or duplicated the bar payout");
    return empty;
}

void finish(const TrialFiles &files) {
    files.verify();
    files.cleanup();
    check(!std::filesystem::exists(files.root), "Timeline test leaked a disposable database");
}

History decision(const History &start, Route route, Exit exit = Exit::Radio) {
    const auto slot = route == Route::Divinopolis ? Slot::Sunday : Slot::Saturday;
    return start.record({Id::Transport, int(itinerary::Transport::LeaveWithBeto)})
        .record({Id::Amp, int(Amp::Jo)})
        .record({Id::Reply, int(Reply::PromiseSaturday)})
        .record({Id::Duel, int(Result::Won), int(slot)})
        .record({Id::Opening})
        .record({Id::Exit, int(exit)})
        .record({Id::Contract, int(route)});
}

// The only durable input is the disposable ledger. A separately supplied
// festival record stays in memory and never claims to be an extra SQL row.
std::string archiveFor(const TrialFiles &files, const History &trip,
                       const std::optional<festival::Record> &record = {}) {
    const auto memory = memory::Contract::capture(files.report, trip, record);
    return archive::encode(memory, files.report, trip);
}

View recall(const TrialFiles &files, const History &loaded, const std::string &payload) {
    const auto evidence = archive::decode(payload, files.report, loaded).restore(files.report, loaded);
    check(!evidence.gate, "A fixed fee turned into ticket sales");
    return project(loaded, evidence.afternoon);
}

void routeTest(Route route) {
    TrialFiles files;
    const auto signedDate = decision(start(files), route);
    const bool festivalDate = route == Route::Divinopolis;
    const auto slot = festivalDate ? Slot::Sunday : Slot::Saturday;
    const auto moment = festivalDate ? Moment::SundayOpening : Moment::SaturdayOpening;
    const auto expected =
        route == Route::Decline ? signedDate : signedDate.record({Id::Depart}).record({Id::Settlement});
    const auto before = project(expected);
    check(project(files.open().append(0, expected.events())) == before,
          "Event order changed during confirmation");
    const auto loaded = reopen(files, expected);
    const auto after = project(loaded);
    check(after.assigned == slot && std::ranges::count(after.order, moment, &Step::moment) == 1 &&
              after.ninaTrustDelta == (festivalDate ? 5 : -10) && after.favor == Favor::Pending &&
              after.liaDebut == festivalDate && after.writtenDealRequested == !festivalDate &&
              after.contagem->chemistry == 75 && after.route == route,
          "Betim slot, promise or favor changed");
    if (route == Route::Decline) {
        check(after.balance == 98'900 && after.contract == Contract::Declined && after.documentedShows == 3 &&
                  !after.receipt && after.afternoon == Afternoon::NotApplicable &&
                  after.order.back().place == Place::Betim,
              "Declining created a trip, show or fee");
        rejects<std::invalid_argument>([&] { (void)archiveFor(files, loaded); });
    } else {
        const auto trip = signedDate.record({Id::Depart});
        check(after.balance == (festivalDate ? 111'900 : 124'100) && after.contract == Contract::Settled &&
                  after.documentedShows == 4 && after.receipt->commission == (festivalDate ? 0 : 2'800) &&
                  after.order.back().moment == Moment::ShowNight &&
                  after.order.back().place == (festivalDate ? Place::Divinopolis : Place::BeloHorizonte),
              "Wrong city, payment or count of confirmed performances");
        check(recall(files, loaded, archiveFor(files, trip)) == after,
              "An archive without a soundcheck invented one");
        if (festivalDate) {
            const auto lia = Session(trip).choose(festival::Choice::ExtraLia).record();
            const auto supported = recall(files, loaded, archiveFor(files, trip, lia));
            check(supported == project(expected, lia) && supported.afternoon == Afternoon::ExtraLia &&
                      after.afternoon == Afternoon::Unrecorded &&
                      supported.documentedShows == after.documentedShows &&
                      supported.balance == after.balance && supported.order.size() == after.order.size() + 1,
                  "Lia was inferred without evidence or counted as a paid show");
        }
    }
    const auto image = bytes(files.target());
    check(project(files.open().append(0, expected.events())) == before && bytes(files.target()) == image,
          "An identical retry added another date");
    finish(files);
}

// Commit one row at a time so every prefix is actually opened from SQLite.
// A prefix is a checkpoint, never proof that the next choice was made.
View festivalPrefixes(bool early) {
    TrialFiles files;
    const auto startLog = start(files);
    const auto empty = project(reopen(files, startLog));
    check(!empty.contagem && empty.order.empty() && !empty.assigned && !empty.ninaTrustDelta &&
              !empty.receipt && empty.favor == Favor::Unknown,
          "An empty ledger fabricated an opening or relationship");
    const auto trip = decision(startLog, Route::Divinopolis).record({Id::Depart});
    const auto jo = Session(trip).choose(festival::Choice::HelpJo);
    const auto lia = Session(trip).choose(festival::Choice::ExtraLia);
    const auto first = jo.history().record({Id::Settlement});
    const auto later = trip.record({Id::Settlement}).record({Id::Reunion});
    const auto &path = early ? first : later;
    const auto &other = early ? later : first;
    const auto record = early ? jo.record() : lia.record();
    const auto rehearsal = archiveFor(files, trip, lia.record());
    const auto setup = archiveFor(files, jo.history(), jo.record());
    const auto &payload = early ? setup : rehearsal;
    const auto &opposite = early ? rehearsal : setup;
    const auto rows = path.events();
    const auto arrival = trip.events().size();
    View final;
    for (std::size_t length = 1; length <= rows.size(); ++length) {
        const auto expected = startLog.resume(rows.first(length));
        const auto row = rows.subspan(length - 1, 1);
        const auto at = trial::Revision(length - 1);
        if (length > arrival) {
            const auto image = bytes(files.target());
            rejects<trial::Interrupted>([&] { files.open().append(at, row, trial::Stop::BeforeCommit); });
            const auto prior = reopen(files, startLog.resume(rows.first(length - 1)));
            check(project(prior) != project(expected) && bytes(files.target()) == image,
                  "A rolled-back receipt or favor appeared in the timeline");
        }
        (void)files.open().append(at, row);
        const auto loaded = reopen(files, expected);
        const auto plain = project(loaded);
        check(plain.answer.has_value() == (length >= 3) && plain.assigned.has_value() == (length >= 4) &&
                  plain.ninaTrustDelta.has_value() == (length >= 4) &&
                  plain.liaDebut.has_value() == (length >= 5),
              "Partial history assigned the Saturday promise or performance early");
        const bool paid = length >= arrival + (early ? 2 : 1);
        const bool helped = length >= arrival + (early ? 1 : 2);
        const auto favor = length < 2 ? Favor::Unknown
                                      : (!helped ? Favor::Pending
                                         : early ? Favor::PaidDivinopolis
                                                 : Favor::PaidSabara);
        const auto contract = length < 7         ? Contract::None
                              : length < arrival ? Contract::Signed
                              : paid             ? Contract::Settled
                                                 : Contract::AwaitingSettlement;
        check(plain.favor == favor && plain.contract == contract && plain.receipt.has_value() == paid &&
                  plain.documentedShows == 2 + int(length >= 5) + int(paid) &&
                  plain.balance == 62'900 + (length >= 5 ? 22'000 : 0) - (length >= arrival ? 8'000 : 0) +
                                       (paid ? 35'000 : 0),
              "Incomplete receipt, wrong debt or payment counted twice");
        if (length < arrival) {
            rejects<std::invalid_argument>([&] { (void)recall(files, loaded, rehearsal); });
            continue;
        }
        check(plain.afternoon == (early && helped ? Afternoon::SetupJo : Afternoon::Unrecorded),
              "Inferred an unrecorded soundcheck");
        if (length == arrival)
            rejects<std::invalid_argument>([&] { (void)recall(files, loaded, setup); });
        if (length > arrival)
            rejects<std::invalid_argument>([&] { (void)recall(files, loaded, opposite); });
        if (!early || helped) {
            final = recall(files, loaded, payload);
            check(final == project(expected, record) && final.balance == plain.balance &&
                      final.documentedShows == plain.documentedShows && final.favor == plain.favor,
                  "Independent rehearsal changed the committed prefix");
        }
    }
    const auto image = bytes(files.target());
    rejects<trial::Conflict>([&] { files.open().append(trial::Revision(arrival), other.events().last(2)); });
    check(recall(files, reopen(files, path), payload) == final && bytes(files.target()) == image,
          "An incompatible event order displaced the winning timeline");
    finish(files);
    return final;
}

void orderedChoices() {
    TrialFiles files;
    const auto initial = start(files);
    const auto signedDate = decision(initial, Route::Divinopolis, Exit::LoadGear);
    const auto opening = initial.resume(signedDate.events().first(6));
    const auto left = opening.record({Id::Connector}).record({Id::DeclineDario}).record({Id::Pedal});
    const auto right = opening.record({Id::Pedal}).record({Id::DeclineDario}).record({Id::Connector});
    check(project(left) != project(right) && left.balance() == right.balance() &&
              project(left).favor == Favor::PaidBetim && project(right).favor == Favor::PaidBetim,
          "Equivalent purchases lost the order of the choices");
    (void)files.open().append(0, left.events());
    const auto image = bytes(files.target());
    rejects<trial::Conflict>([&] { files.open().append(0, right.events()); });
    check(project(reopen(files, left)) == project(left) && bytes(files.target()) == image,
          "Reordered purchases replaced the confirmed history");
    finish(files);
}
} // namespace

int main() try {
    for (auto route : {Route::BeloHorizonte, Route::Divinopolis, Route::Decline})
        routeTest(route);
    const auto early = festivalPrefixes(true);
    const auto late = festivalPrefixes(false);
    check(early != late && early.balance == late.balance && early.receipt == late.receipt &&
              early.ninaTrustDelta == late.ninaTrustDelta && early.documentedShows == late.documentedShows &&
              early.order.back().moment == Moment::ShowNight &&
              late.order.back().moment == Moment::LaterMeeting && early.afternoon == Afternoon::SetupJo &&
              late.afternoon == Afternoon::ExtraLia,
          "A closing balance alone cannot identify the order of the meetings");
    orderedChoices();
    std::cout << "Timeline archives: " << reopens
              << " verified reopens, BH 124100, Divinopolis 111900, declined 98900 cents.\n";
} catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
}
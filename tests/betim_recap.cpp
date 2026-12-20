#include "../src/career/betim_recap.h"
#include "../src/career/betim_trial.h"
#include "../src/stage/betim_visit.h"
#include <iostream>
#include <iterator>

namespace {
namespace fs = std::filesystem;
namespace stage = riffstorm::stage::betim;
using namespace career;
using namespace career::betim;
using events::History;
using events::Id;
using itinerary::Plan;
using itinerary::Record;
using recap::evidence;
using enum itinerary::Transport;
using enum booking::Route;
using enum v1::Event;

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

void same(const History &left, const History &right) {
    require(left.balance() == right.balance() && std::ranges::equal(left.events(), right.events()),
            "Evidence changed on replay");
}

std::string bytes(const fs::path &file) {
    std::ifstream stream(file, std::ios::binary);
    require(bool(stream), "Missing fixture");
    return {std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>()};
}

struct Fixture {
    const fs::path root = fs::current_path() / ("recap-" + std::to_string(GetCurrentProcessId()) + "-" +
                                                std::to_string(GetTickCount64()));
    const fs::path original = root / "synthetic-v1.sqlite3";
    migration::Ticket ticket;
    migration::Report report;

    Fixture() { require(fs::create_directory(root), "Existing fixture"); }
    Fixture(const Fixture &) = delete;
    Fixture &operator=(const Fixture &) = delete;
    fs::path copy() const { return ticket.folder / "input-v1.trial"; }
    fs::path target() const { return ticket.folder / "slot-0.trial"; }
    void prepare() {
        Store(original).choose(Choice::Promote);
        Store(original).finish(Stage::Garage, 80, false);
        Store(original).finish(Stage::Club, 90, false);
        migration::Trial supervisor(root);
        ticket = supervisor.handoff();
        createBackup(original, copy());
        supervisor.prepare(0);
        supervisor.detach();
        report = supervisor.resume(0);
    }
    trial::Ledger ledger() const { return trial::Ledger(ticket, report); }
    void cleanup() const {
        std::error_code ignored;
        if (!ticket.folder.empty()) {
            fs::remove(target(), ignored);
            fs::remove(copy(), ignored);
            fs::remove(ticket.folder / "DISPOSABLE-TEST", ignored);
            fs::remove(ticket.folder, ignored);
        }
        fs::remove(original, ignored);
        fs::remove(root, ignored);
    }
    ~Fixture() { cleanup(); }
};

Visit perform(const Plan &source, itinerary::Transport transport, Amp amp, stage::Reply answer,
              battle::Outcome outcome, stage::Saturday saturday, Exit departure) {
    stage::VisitSequence show(Visit(source.choose(transport)), amp);
    rejects([&] { (void)evidence(source, show.visit()); }, "Accepted soundcheck as opening");
    require(show.skip() && show.choose(answer) && show.skip() && show.start() && show.track(0),
            "Cannot enter stage");
    require(show.track(82'000, outcome), "Stage rejected judgement");
    if (outcome == battle::Outcome::Win)
        require(show.choose(saturday), "Cannot choose Saturday");
    require(show.skip() && show.choose(departure) && show.readyForOpening(), "No pending exit");
    rejects([&] { (void)evidence(source, show.visit()); }, "Paid for a pending departure");
    rejects([&] { (void)evidence(source, show.visit().finishOpening()); }, "Missing departure accepted");
    require(show.finishOpening() && !show.finishOpening(), "Stage did not finish exactly once");
    return show.visit();
}

Visit saturday(const Plan &source, Exit exit) {
    return perform(source, LeaveWithBeto, Amp::Jo, stage::Reply::InviteLia, battle::Outcome::Win,
                   stage::Saturday::Band, exit);
}

void branches(const Plan &source) {
    int count = 0;
    for (auto transport : {Van, LeaveWithBeto}) {
        for (auto amp : {Amp::Own, Amp::Jo}) {
            if (transport == Van && amp == Amp::Jo)
                continue;
            for (auto answer : {stage::Reply::Promise, stage::Reply::InviteLia}) {
                for (int ending = 0; ending < 3; ++ending) {
                    const auto verdict = ending == 2 ? battle::Outcome::Loss : battle::Outcome::Win;
                    const auto slot = ending == 0 ? stage::Saturday::Band : stage::Saturday::Jo;
                    for (auto exit : {Exit::Radio, amp == Amp::Jo ? Exit::LoadGear : Exit::SkipRadio}) {
                        const auto show = perform(source, transport, amp, answer, verdict, slot, exit);
                        const auto proof = evidence(source, show);
                        const auto rows = proof.events();
                        const auto replayed = proof.visit().value();
                        require(rows.size() == 6 && rows[0].command.id == Id::Transport &&
                                    rows[1].command.id == Id::Amp && rows[2].command.id == Id::Reply &&
                                    rows[3].command == events::Command{Id::Duel, int(*show.initialResult()),
                                                                       int(*show.slot())} &&
                                    rows[3].delta == 0 && rows[4].command.id == Id::Opening &&
                                    rows[5].command == events::Command{Id::Exit, int(exit)} &&
                                    rows[5].delta == 0,
                                "A stage event was omitted or split");
                        require(replayed.referral() == show.referral() &&
                                    replayed.balance() == show.balance() &&
                                    replayed.reputation() == show.reputation() &&
                                    replayed.owesJo() == show.owesJo() &&
                                    replayed.ninaTrustDelta() == show.ninaTrustDelta(),
                                "Stage consequences drifted");
                        for (std::size_t i = 0; i <= rows.size(); ++i) {
                            const auto prior = History(source).resume(rows.first(i));
                            same(evidence(prior, show), proof);
                        }
                        ++count;
                    }
                }
            }
        }
    }
    require(count == 36, "Skipped stage branches");
}

void invalid(const Plan &source) {
    const auto help = saturday(source, Exit::LoadGear);
    const auto accepted = evidence(source, help);
    rejects([&] { (void)evidence(source, help.buy(Item::VolumePedal)); }, "Discarded pedal purchase");
    rejects([&] { (void)evidence(source, help.buy(Item::Connector)); }, "Discarded connector purchase");
    rejects([&] { (void)evidence(source, help.declineDario()); }, "Discarded manager decision");
    rejects([&] { (void)evidence(source, help.choose(Decline)); }, "Discarded a refusal");
    rejects([&] { (void)evidence(source, help.choose(BeloHorizonte).depart().settle()); },
            "Discarded a paid date");
    rejects([&] { (void)evidence(source.choose(Van), help); }, "Supplied preselected transport");
    rejects([&] { (void)evidence(Plan{}, help); }, "Supplied incomplete origin");
    constexpr std::array<Record, 3> alternate{{{Decision, int(Choice::Rehearse)}, {Garage, 81}, {Club, 80}}};
    const Plan other(alternate);
    require(other.balance() == source.balance() && other.chapter() != source.chapter(),
            "Need equal-cash histories");
    rejects([&] { (void)evidence(other, help); }, "Used cash as identity");
    rejects([&] { (void)evidence(accepted, saturday(other, Exit::LoadGear)); },
            "Replaced v1 on identical events");
    same(evidence(accepted, help), accepted);
}

void roundTrip(const Fixture &f, const Plan &source) {
    const auto baseline = f.ledger().initialize();
    const auto stageRadio = saturday(source, Exit::Radio);
    const auto stageHelp = saturday(source, Exit::LoadGear);
    const auto proof = evidence(baseline, stageRadio);
    const auto conflict = evidence(baseline, stageHelp);
    require(proof.balance() == 102'000 && conflict.balance() == proof.balance() &&
                proof.visit().value().owesJo() && !conflict.visit().value().owesJo(),
            "Expected an equal-money conflict");
    const auto empty = bytes(f.target());
    rejects<trial::Interrupted>([&] { f.ledger().append(0, proof.events(), trial::Stop::BeforeCommit); },
                                "Opening bundle did not roll back");
    same(f.ledger().load(), baseline);
    require(bytes(f.target()) == empty, "Partial stage result persisted");
    same(f.ledger().append(0, proof.events()), proof);
    const auto restored = f.ledger().load();
    same(restored, proof);
    const auto saved = bytes(f.target());
    rejects([&] { (void)evidence(restored, stageHelp); }, "Changed a confirmed exit in memory");
    rejects<trial::Conflict>([&] { f.ledger().append(0, conflict.events()); },
                             "Conflicting radio exit on disk");
    same(f.ledger().append(0, proof.events()), proof);
    require(bytes(f.target()) == saved, "Retry changed a stored choice");

    auto current = restored;
    const std::array<events::Command, 4> later{
        {{Id::Contract, int(SeteLagoas)}, {Id::Depart}, {Id::Settlement, 133}, {Id::Reunion}}};
    for (auto command : later) {
        const auto expected = current.record(command);
        same(f.ledger().append(std::int64_t(current.events().size()), expected.events().last(1)), expected);
        current = f.ledger().load();
        same(current, expected);
        same(evidence(current, stageRadio), current);
    }
    const auto end = current.visit().value();
    const auto receipt = end.date().value().receipt().value();
    require(receipt.payers == 133 && receipt.payout() == 33'250 && end.balance() == 127'250 &&
                end.reputation() == 50 && !end.owesJo() && end.benchOpen(),
            "Lost ticket revenue, radio or settlement of the favor");
    const auto complete = bytes(f.target());
    same(f.ledger().append(0, proof.events()), current);
    rejects<trial::Conflict>([&] { f.ledger().append(0, conflict.events()); },
                             "Late conflicting exit accepted");
    same(f.ledger().load(), current);
    require(complete == bytes(f.target()), "Late replay rewrote the contract");
}
} // namespace

int main() {
    try {
        Fixture f;
        f.prepare();
        const auto original = bytes(f.original);
        const auto snapshot = bytes(f.copy());
        const auto source = legacy::read(f.copy());
        branches(source);
        invalid(source);
        roundTrip(f, source);
        require(migration::Trial(f.ticket).resume(0) == f.report && bytes(f.original) == original &&
                    bytes(f.copy()) == snapshot,
                "Changed original chapter");
        f.cleanup();
        require(!fs::exists(f.root), "Leaked a recap fixture");
        std::cout << "Betim recap OK: 36 branches, 252 prefixes, rollback, exit conflict and 133 payers\n";
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}

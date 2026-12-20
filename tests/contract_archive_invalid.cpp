#include "../src/career/contract_archive.h"
#include <iostream>
#include <limits>

namespace {
using namespace career;
using namespace career::betim;
using archive::decode;
using archive::encode;
using booking::Route;
using events::History;
using events::Id;
using memory::Contract;
using Json = nlohmann::json;

int refusals = 0;
void check(bool ok, const char *message) {
    if (!ok)
        throw std::runtime_error(message);
}
void reject(auto action) {
    try {
        action();
    } catch (const std::invalid_argument &) {
        ++refusals;
        return;
    }
    throw std::runtime_error("Accepted invalid archive #" + std::to_string(refusals + 1));
}

migration::Report source() {
    migration::Report report;
    report.careerId = "037fb74e-94de-47fb-8d37-397f10d112aa";
    report.bandId = "fbfb10b6-685b-4262-80aa-7fdd30cbea62";
    report.musicianId = "1f1b994a-3f31-4780-b06d-681db0bbdce7";
    report.events = {
        {v1::Event::Decision, int(Choice::Promote)}, {v1::Event::Garage, 80}, {v1::Event::Club, 90}};
    report.chapter = itinerary::Plan(report.events).chapter();
    report.cashCents = report.chapter.cash * 100;
    return report;
}

History trip(const migration::Report &report, Route route) {
    const auto slot = route == Route::Divinopolis ? Slot::Sunday : Slot::Saturday;
    return History(itinerary::Plan(report.events))
        .record({Id::Transport, int(itinerary::Transport::LeaveWithBeto)})
        .record({Id::Amp, int(Amp::Jo)})
        .record({Id::Reply, int(Reply::RehearseWithLia)})
        .record({Id::Duel, int(Result::Won), int(slot)})
        .record({Id::Opening})
        .record({Id::Exit, int(Exit::Radio)})
        .record({Id::Contract, int(route)})
        .record({Id::Depart});
}

void malformed(const migration::Report &owner, const History &history, const std::string &text) {
    const auto bad = [&](const std::string &bytes) { reject([&] { (void)decode(bytes, owner, history); }); };
    const auto change = [&](auto mutate) {
        auto data = Json::parse(text);
        mutate(data);
        bad(data.dump());
    };
    bad("");
    bad("[]");
    bad(text.substr(0, text.size() - 1));
    bad(text + "{}");
    bad(text + std::string("\0junk", 5));
    bad(std::string(65537, ' ') + text);
    bad(std::string(30, '[') + text + std::string(30, ']'));
    bad("{\"version\":1," + text.substr(1));
    auto duplicate = text;
    duplicate.insert(duplicate.find("\"kind\":"), "\"kind\":\"paid\",");
    bad(duplicate);
    for (auto key : {"format", "version", "binding", "afternoon", "gate"})
        change([&](Json &j) { j.erase(key); });
    for (auto key : {"slot", "career", "band", "musician", "cashCents", "milestones", "trip"})
        change([&](Json &j) { j["binding"].erase(key); });
    for (auto key : {"id", "kind", "source"})
        change([&](Json &j) { j["gate"][0].erase(key); });
    for (const auto &n : Json::array({nullptr, false, "1", 0, -1, 1.0, archive::version + 1}))
        change([&](Json &j) { j["version"] = n; });
    change([](Json &j) { j["format"] = "another.game"; });
    change([](Json &j) { j["other"] = 1; });
    change([](Json &j) { j["binding"]["slot"] = 0.0; });
    change([](Json &j) { j["binding"]["trip"][0][0] = 2; });
    change([](Json &j) { j["binding"]["trip"][1][1] = "2"; });
    change([](Json &j) { j["binding"]["trip"][1][2] = true; });
    change([](Json &j) { j["binding"]["trip"][0][4] = 0; });
    change([](Json &j) { j["binding"]["trip"].back()[6] = std::uint64_t(-8'000); });
    change([](Json &j) { j["binding"]["trip"].back()[7] = 94'000.0; });
    change([](Json &j) { std::swap(j["binding"]["trip"][0], j["binding"]["trip"][1]); });
    change([](Json &j) { j["binding"]["milestones"][1][1] = 81; });
    change([](Json &j) { j["binding"]["cashCents"] = 66001; });
    change([](Json &j) { j["binding"]["band"] = nullptr; });
    change([](Json &j) { j["binding"]["musician"] = j.at("binding").at("career"); });
    change([](Json &j) { j["afternoon"] = "lia"; });
    change([](Json &j) { j["afternoon"] = true; });
    change([](Json &j) { j["gate"] = Json::object(); });
    change([](Json &j) { j["gate"] = Json::array(); });
    change([](Json &j) { j["gate"][1]["kind"] = "paid"; });
    change([](Json &j) { j["gate"][0]["kind"] = "vip"; });
    change([](Json &j) { j["gate"][0]["source"] = "internet"; });
    change([](Json &j) { j["gate"][0]["kind"] = 0; });
    change([](Json &j) { j["gate"][1]["source"] = false; });
    change([](Json &j) { j["gate"][0]["unused"] = 0; });
    for (const auto &id : Json::array({nullptr, true, -1, 0, "1", 1.0, std::uint64_t(1) << 63,
                                       (std::numeric_limits<std::uint64_t>::max)()}))
        change([&](Json &j) { j["gate"][0]["id"] = id; });
    change([](Json &j) { j["gate"][1]["id"] = j.at("gate").at(0).at("id"); });
    change([](Json &j) {
        auto row = j.at("gate").at(0);
        j["gate"].push_back(row);
    });
    change([](Json &j) {
        const auto courtesy = j.at("gate").at(1);
        for (int id = 100; id < 299; ++id) {
            j["gate"].push_back(courtesy);
            j["gate"].back()["id"] = id;
        }
    });
}

void gateReplay(const migration::Report &owner) {
    const auto arrival = trip(owner, Route::SeteLagoas);
    const auto gate = sete::Gate{}
                          .record({1, sete::Source::Door, sete::Kind::Paid})
                          .record({2, sete::Source::Advance, sete::Kind::Courtesy});
    const auto saved = Contract::capture(owner, arrival, {}, gate);
    const auto text = encode(saved, owner, arrival);
    const auto paid = arrival.record({Id::Settlement, 1});
    const auto reopened = History(itinerary::Plan(owner.events)).resume(paid.events());
    const auto first = decode(text, owner, reopened);
    malformed(owner, reopened, text);

    // Without an independent accepted snapshot the current aggregate cannot
    // authenticate different stubs. The pinned retry must reject every swap.
    for (int caseId = 0; caseId < 5; ++caseId) {
        auto data = Json::parse(text);
        auto &stubs = data["gate"];
        switch (caseId) {
        case 0:
            stubs[0]["id"] = 10;
            break;
        case 1:
            stubs[1]["id"] = 10;
            break;
        case 2:
            stubs[0]["source"] = "advance";
            break;
        case 3:
            std::swap(stubs[0]["kind"], stubs[1]["kind"]);
            break;
        case 4:
            stubs = nullptr;
            break;
        }
        const auto changed = data.dump();
        check(decode(changed, owner, reopened) != first,
              "A replacement was silently treated as the same evidence");
        reject([&] { (void)decode(changed, owner, reopened, &first); });
    }
    auto other = owner;
    other.bandId.front() = '0';
    reject([&] { (void)decode(text, other, reopened); });
    reject([&] { (void)encode(first, other, reopened); });
    reject([&] { (void)decode(text, owner, History(itinerary::Plan(owner.events))); });
    reject([&] { (void)decode(text, owner, arrival.record({Id::Settlement, 0})); });
    reject([&] { (void)decode(text, owner, trip(owner, Route::BeloHorizonte)); });

    // Independently imported chapter with equal cash, different decisions
    // and the same v2 rows must not fit the original binding.
    other = owner;
    other.events = {
        {v1::Event::Decision, int(Choice::Rehearse)}, {v1::Event::Garage, 81}, {v1::Event::Club, 80}};
    other.chapter = itinerary::Plan(other.events).chapter();
    const auto different = History(itinerary::Plan(other.events)).resume(paid.events());
    check(different.balance() == paid.balance(), "Expected equal-cash histories");
    reject([&] { (void)decode(text, other, different); });
    reject([&] { (void)decode(text, owner, different); });

    const auto retry = decode(text, owner, reopened, &first);
    check(retry == first && encode(retry, owner, reopened) == text && reopened.balance() == 94'250 &&
              std::ranges::equal(reopened.events(), paid.events()),
          "Failed retries altered the accepted evidence");
}

void festivalReplay(const migration::Report &owner) {
    const auto arrival = trip(owner, Route::Divinopolis);
    const auto jo = festival::Session(arrival).choose(festival::Choice::HelpJo);
    const auto lia = festival::Session(arrival).choose(festival::Choice::ExtraLia);
    const auto early = jo.history().record({Id::Settlement});
    const auto late = arrival.record({Id::Settlement}).record({Id::Reunion});
    const auto setup = encode(Contract::capture(owner, early, jo.record()), owner, early);
    const auto rehearsal = encode(Contract::capture(owner, late, lia.record()), owner, late);
    reject([&] { (void)decode(setup, owner, late); });
    reject([&] { (void)decode(setup, owner, arrival); });
    reject([&] { (void)decode(rehearsal, owner, early); });
    const auto remembered = decode(rehearsal, owner, late);
    auto swapped = Json::parse(rehearsal);
    swapped["afternoon"] = nullptr;
    reject([&] { (void)decode(swapped.dump(), owner, late, &remembered); });
    swapped["afternoon"] = "both";
    reject([&] { (void)decode(swapped.dump(), owner, late); });
    swapped["afternoon"] = "lia";
    swapped["gate"] = Json::array();
    reject([&] { (void)decode(swapped.dump(), owner, late); });
    check(decode(rehearsal, owner, late, &remembered) == remembered, "A conflict replaced Lia's soundcheck");
}
} // namespace

int main() try {
    const auto owner = source();
    gateReplay(owner);
    festivalReplay(owner);
    std::cout << "Contract archive rejection: " << refusals
              << " invalid or conflicting inputs, exact retries OK.\n";
} catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
}
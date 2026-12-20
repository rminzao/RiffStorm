#pragma once
#include "contract_memory.h"
#include <json.hpp>
#include <cstdint>
#include <limits>
#include <set>
#include <string>
#include <string_view>

// C07 in-memory rehearsal only. The binding is compared with an independently
// verified trial and history. It is not a signature or evidence of a sale.
namespace career::betim::archive {
inline constexpr unsigned version = 1;

namespace detail {
using Json = nlohmann::json;

inline void require(bool ok) {
    if (!ok)
        throw std::invalid_argument("Lembrança de contrato inválida ou incompatível.");
}

inline Json read(std::string_view text) {
    // Even 200 maximum-width stubs and the full trip fit comfortably. Reject
    // ambiguous objects before the JSON parser can replace a duplicate key.
    require(text.size() <= 64 * 1024 && text.find('\0') == text.npos);
    std::vector<std::set<std::string>> keys;
    const auto inspect = [&](int depth, Json::parse_event_t event, Json &parsed) {
        require(depth <= 8);
        using enum Json::parse_event_t;
        if (event == object_start)
            keys.emplace_back();
        else if (event == key)
            require(keys.back().insert(parsed.get<std::string>()).second);
        else if (event == object_end)
            keys.pop_back();
        return true;
    };
    return Json::parse(text, inspect);
}

inline std::span<const events::Event> trip(const events::History &history) {
    const auto rows = history.events();
    for (std::size_t i = 0; i < rows.size(); ++i)
        if (rows[i].command.id == events::Id::Depart)
            return rows.first(i + 1);
    throw std::invalid_argument("Não há partida confirmada para esta lembrança.");
}

// Never rebuild a band, a payment or its journey from untrusted fields.
// The ordered prefix ends at Depart, so a later settlement and reunion can
// still use the same memory. Session verifies the order of those later rows.
inline Json binding(const migration::Report &report, std::span<const events::Event> prefix) {
    Json milestones = Json::array(), rows = Json::array();
    for (const auto &step : report.events)
        milestones.push_back({int(step.kind), step.value});
    const auto arg = [](std::optional<int> n) { return n ? Json(*n) : Json(nullptr); };
    for (const auto &row : prefix) {
        const auto &cmd = row.command;
        rows.push_back({row.rules, row.ordinal, int(cmd.id), arg(cmd.first), arg(cmd.second), arg(cmd.third),
                        row.delta, row.balance});
    }
    return {{"slot", report.slot},
            {"career", report.careerId},
            {"band", report.bandId},
            {"musician", report.musicianId},
            {"cashCents", report.cashCents},
            {"milestones", milestones},
            {"trip", rows}};
}

inline std::optional<sete::Gate> gate(const Json &rows) {
    if (rows.is_null())
        return {};
    require(rows.is_array() &&
            rows.size() <= std::size_t(booking::quote(booking::Route::SeteLagoas).capacity));
    std::vector<sete::Stub> stubs;
    for (const auto &row : rows) {
        require(row.is_object() && row.size() == 3);
        const auto &id = row.at("id"), &desk = row.at("source"), &kind = row.at("kind");
        require(id.is_number_unsigned() &&
                id.get<std::uint64_t>() <= std::uint64_t((std::numeric_limits<std::int64_t>::max)()));
        require((desk == "advance" || desk == "door") && (kind == "paid" || kind == "courtesy"));
        stubs.push_back({id.get<std::int64_t>(),
                         desk == "advance" ? sete::Source::Advance : sete::Source::Door,
                         kind == "paid" ? sete::Kind::Paid : sete::Kind::Courtesy});
    }
    const auto result = sete::Gate{}.batch(stubs);
    require(result.stubs().size() == stubs.size());
    return result;
}
} // namespace detail

[[nodiscard]] inline std::string encode(const memory::Contract &saved, const migration::Report &report,
                                        const events::History &history) {
    const auto evidence = saved.restore(report, history);
    detail::Json afternoon = nullptr, tickets = nullptr;
    if (evidence.afternoon) {
        const auto session = festival::Session::resume(history, *evidence.afternoon);
        afternoon = session.choice() == festival::Choice::HelpJo ? "jo" : "lia";
    }
    if (evidence.gate) {
        tickets = detail::Json::array();
        for (const auto &stub : evidence.gate->stubs())
            tickets.push_back({{"id", stub.id},
                               {"source", stub.source == sete::Source::Advance ? "advance" : "door"},
                               {"kind", stub.kind == sete::Kind::Paid ? "paid" : "courtesy"}});
    }
    return detail::Json{{"format", "riffstorm.contract"},
                        {"version", version},
                        {"binding", detail::binding(report, detail::trip(history))},
                        {"afternoon", afternoon},
                        {"gate", tickets}}
        .dump();
}

// On a retry, pass the first accepted memory to detect swapped stubs even
// when the aggregate payer count in the ledger could not tell them apart.
[[nodiscard]] inline memory::Contract decode(std::string_view text, const migration::Report &report,
                                             const events::History &history,
                                             const memory::Contract *confirmed = nullptr) try {
    using detail::require;
    const auto data = detail::read(text);
    require(data.is_object() && data.size() == 5 && data.at("format") == "riffstorm.contract" &&
            data.at("version").is_number_unsigned() && data.at("version") == version);
    const auto prefix = detail::trip(history);
    // Canonical object dumps compare strict integer types without coercion
    // between doubles and 64-bit integers or signed and unsigned wraparound.
    require(data.at("binding").dump() == detail::binding(report, prefix).dump());
    std::optional<festival::Record> afternoon;
    const auto &choice = data.at("afternoon");
    if (!choice.is_null()) {
        require(choice == "jo" || choice == "lia");
        const auto arrival = events::History(itinerary::Plan(report.events)).resume(prefix);
        afternoon = festival::Session(arrival)
                        .choose(choice == "jo" ? festival::Choice::HelpJo : festival::Choice::ExtraLia)
                        .record();
    }
    const auto saved = memory::Contract::capture(report, history, afternoon, detail::gate(data.at("gate")));
    require(!confirmed || *confirmed == saved);
    return saved;
} catch (const nlohmann::json::exception &) {
    throw std::invalid_argument("Formato inválido na lembrança de contrato.");
}
} // namespace career::betim::archive

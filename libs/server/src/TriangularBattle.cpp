/*
 * OpenKal - an open source KalOnline client and server.
 * Copyright (C) 2026 OpenKal contributors
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "openkal/server/TriangularBattle.h"

#include "openkal/map/WorldGrid.h"
#include "openkal/platform/File.h"
#include "openkal/platform/Json.h"
#include "openkal/server/Honor.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <set>
#include <string_view>
#include <utility>

namespace openkal::server {
    namespace {
        using platform::Json;

        constexpr std::int64_t kDay = 86400;
        constexpr std::int64_t kWeek = 7 * kDay;
        constexpr std::int64_t kMaximumJsonInteger = 9007199254740991LL;
        constexpr int kMaximumWorldPixel = map::kWorldCellSlots * map::kWorldSize - 1;
        constexpr std::size_t kMaxPlayers = 90;

        bool integer(const Json& value, std::int64_t min, std::int64_t max) {
            return value.is_number() && value.number() >= static_cast<double>(min) &&
                   value.number() <= static_cast<double>(max) &&
                   std::floor(value.number()) == value.number();
        }

        bool fields(const Json& object,
                    std::initializer_list<std::string_view> expected,
                    std::string& error) {
            if (!object.is_object()) {
                error = "Expected an object.";
                return false;
            }
            for (const auto& entry : object.object()) {
                if (std::find(expected.begin(), expected.end(), entry.first) == expected.end()) {
                    error = "Unknown setting " + entry.first + ".";
                    return false;
                }
            }
            return true;
        }

        bool read(const Json& object, const char* key, int& out, int minimum, int maximum) {
            const auto* value = object.get(key);
            if (!value) {
                return true;
            }
            if (!integer(*value, minimum, maximum)) {
                return false;
            }
            out = value->as_int();
            return true;
        }

        template <std::size_t N>
        bool array(const Json& value, std::array<int, N>& out, int minimum, int maximum) {
            if (!value.is_array() || value.array().size() != N) {
                return false;
            }
            for (std::size_t i = 0; i < N; ++i) {
                if (!integer(value.array()[i], minimum, maximum)) {
                    return false;
                }
                out[i] = value.array()[i].as_int();
            }
            return true;
        }

        TriangularRound round_from_registration(const TriangularRules& rules, std::int64_t start) {
            TriangularRound result;
            result.registration = start;
            result.matching = start + rules.registration_seconds;
            result.admission = result.matching + rules.matching_seconds;
            result.battle = result.admission + rules.admission_seconds;
            result.end = result.battle + rules.battle_seconds;
            result.reset = result.end + rules.results_seconds;
            return result;
        }

        std::int64_t week_remainder(std::int64_t seconds) {
            const auto r = seconds % kWeek;
            return r < 0 ? r + kWeek : r;
        }

        void set_number(Json& row, const char* name, std::int64_t value) {
            row.object()[name].set_number(static_cast<double>(value));
        }
    }

    bool TriangularRules::load(const std::string& path, std::string& error) {
        const auto bytes = platform::File::read(path);
        Json root;
        if (!bytes || !platform::json_parse(std::string(bytes->begin(), bytes->end()), root) ||
            !fields(root, {"schema", "enabled", "schedule", "rules", "layout"}, error) ||
            root.at("schema").as_string() != "openkal.triangular_battle/v1" ||
            root.at("enabled").type() != Json::Type::Bool) {
            if (error.empty()) {
                error = "Could not read the openkal.triangular_battle/v1 configuration.";
            }
            return false;
        }

        TriangularRules next;
        next.enabled = root.at("enabled").boolean();
        const auto& schedule = root.at("schedule");
        const auto& rules = root.at("rules");
        if (!fields(schedule,
                    {"utc_offset_minutes",
                     "weekday",
                     "registration_minute",
                     "registration_seconds",
                     "matching_seconds",
                     "admission_seconds",
                     "battle_seconds",
                     "results_seconds"},
                    error) ||
            !read(schedule, "utc_offset_minutes", next.utc_offset_minutes, -720, 840) ||
            !read(schedule, "weekday", next.weekday, 0, 6) ||
            !read(schedule, "registration_minute", next.registration_minute, 0, 1439) ||
            !read(schedule, "registration_seconds", next.registration_seconds, 1, 86400) ||
            !read(schedule, "matching_seconds", next.matching_seconds, 1, 3600) ||
            !read(schedule, "admission_seconds", next.admission_seconds, 1, 3600) ||
            !read(schedule, "battle_seconds", next.battle_seconds, 1, 86400) ||
            !read(schedule, "results_seconds", next.results_seconds, 1, 3600) ||
            !fields(rules,
                    {"minimum_level",
                     "minimum_play_seconds",
                     "respawn_seconds",
                     "respawn_blessing",
                     "essence_seconds",
                     "buff_interval_seconds",
                     "buff_radius",
                     "crash_draw_honor",
                     "minimum_activity",
                     "minimum_skills"},
                    error) ||
            !read(rules, "minimum_level", next.minimum_level, 1, 255) ||
            !read(
                rules, "minimum_play_seconds", next.minimum_play_seconds, 0, next.battle_seconds) ||
            !read(rules, "respawn_seconds", next.respawn_seconds, 1, 3600) ||
            !read(rules, "essence_seconds", next.essence_seconds, 1, 3600) ||
            !read(rules, "buff_interval_seconds", next.buff_interval_seconds, 6, 3600) ||
            !read(rules, "buff_radius", next.buff_radius, 1, 4096) ||
            !read(rules, "crash_draw_honor", next.crash_draw_honor, 0, 10000) ||
            !read(rules, "minimum_activity", next.minimum_activity, 0, 300) ||
            !read(rules, "minimum_skills", next.minimum_skills, 0, 300) ||
            next.minimum_play_seconds > next.battle_seconds) {
            if (error.empty()) {
                error = "Invalid schedule or match rules.";
            }
            return false;
        }

        auto& bonuses = next.respawn_blessing;
        if (const auto* blessing = rules.get("respawn_blessing");
            blessing &&
            (!fields(*blessing,
                     {"duration_seconds", "defense_bonus", "resistance_bonus", "max_hp_bonus"},
                     error) ||
             !read(*blessing, "duration_seconds", bonuses.duration_seconds, 0, 60) ||
             !read(*blessing, "defense_bonus", bonuses.defense_bonus, 0, 10000) ||
             !read(*blessing, "resistance_bonus", bonuses.resistance_bonus, 0, 1000) ||
             !read(*blessing, "max_hp_bonus", bonuses.max_hp_bonus, 0, 100000))) {
            if (error.empty()) {
                error = "Invalid respawn blessing rules.";
            }
            return false;
        }

        const auto& layout = root.at("layout");
        constexpr int max_index = std::numeric_limits<std::uint16_t>::max();
        if (!fields(layout,
                    {"manager_index", "dropped_essence_item", "altar_indices", "camps", "bounds"},
                    error) ||
            !read(layout, "manager_index", next.manager_index, 0, max_index) ||
            !read(layout, "dropped_essence_item", next.dropped_essence_item, 0, max_index) ||
            !array(layout.at("altar_indices"), next.altar_indices, 0, max_index) ||
            !array(layout.at("bounds"), next.bounds, 0, kMaximumWorldPixel) ||
            !layout.at("camps").is_array() || layout.at("camps").array().size() != 3) {
            if (error.empty()) {
                error = "Invalid battlefield layout.";
            }
            return false;
        }
        for (std::size_t i = 0; i < next.camps.size(); ++i) {
            std::array<int, 4> values{};
            if (!array(layout.at("camps").array()[i],
                       values,
                       std::numeric_limits<int>::min(),
                       std::numeric_limits<int>::max()) ||
                values[0] < 0 || values[0] > 255) {
                error = "Invalid camp position.";
                return false;
            }
            next.camps[i] = {values[0], values[1], values[2], values[3]};
        }
        std::set<int> npcs(next.altar_indices.begin(), next.altar_indices.end());
        npcs.insert(next.manager_index);
        std::set<std::pair<int, int>> camps;
        for (const auto& camp : next.camps) {
            camps.emplace(camp.x, camp.y);
        }
        if (next.enabled &&
            (npcs.size() != 4 || npcs.count(0) || next.dropped_essence_item <= 0 ||
             next.bounds[0] >= next.bounds[2] || next.bounds[1] >= next.bounds[3] ||
             camps.size() != 3 ||
             std::any_of(next.camps.begin(), next.camps.end(), [&](const auto& camp) {
                 return !next.contains(camp);
             }))) {
            error =
                "Enabled Triangular Battle requires distinct NPCs, three distinct camps inside the arena and an essence item.";
            return false;
        }
        *this = next;
        error.clear();
        return true;
    }

    TriangularRound TriangularRules::round(std::int64_t now) const {
        const auto offset = static_cast<std::int64_t>(utc_offset_minutes) * 60;
        const auto weekday_time = weekday * kDay + registration_minute * 60;
        const auto elapsed = week_remainder(now + offset + 4 * kDay - weekday_time);
        const auto start = now - elapsed;
        auto result = round_from_registration(*this, start);
        return now < result.reset ? result : round_from_registration(*this, start + kWeek);
    }

    bool TriangularRules::contains(TriangularPosition p) const {
        return p.map == camps.front().map && p.x >= bounds[0] && p.x <= bounds[2] &&
               p.y >= bounds[1] && p.y <= bounds[3];
    }

    TriangularBattle::TriangularBattle(TriangularRules rules,
                                       ITriangularBattleStore& store,
                                       std::uint32_t seed)
        : m_rules(std::move(rules)), m_store(store), m_random(seed) {
        reset_essences();
    }

    const TriangularRules& TriangularBattle::rules() const {
        return m_rules;
    }

    TriangularRound TriangularBattle::round() const {
        return m_round;
    }

    TriangularPhase TriangularBattle::phase(std::int64_t now) const {
        if (now < m_round.registration || now >= m_round.reset || !m_round.registration) {
            return TriangularPhase::Idle;
        }
        if (m_finished || now >= m_round.end) {
            return TriangularPhase::Results;
        }
        if (now >= m_round.battle) {
            return TriangularPhase::Battle;
        }
        if (now >= m_round.admission) {
            return TriangularPhase::Admission;
        }
        return now >= m_round.matching ? TriangularPhase::Matching : TriangularPhase::Registration;
    }

    bool TriangularBattle::restore(std::int64_t now) {
        Json state;
        if (!m_store.load_triangular_battle(state) ||
            !integer(state.at("revision"), 0, kMaximumJsonInteger)) {
            return false;
        }
        m_revision = static_cast<std::uint64_t>(state.at("revision").number());
        if (m_revision == 0) {
            return advance(now);
        }
        if (!integer(state.at("registration"), 1, kMaximumJsonInteger) ||
            !integer(state.at("matching"), 1, kMaximumJsonInteger) ||
            !integer(state.at("admission"), 1, kMaximumJsonInteger) ||
            !integer(state.at("battle"), 1, kMaximumJsonInteger) ||
            !integer(state.at("end"), 1, kMaximumJsonInteger) ||
            !integer(state.at("reset"), 1, kMaximumJsonInteger) ||
            state.at("started").type() != Json::Type::Bool ||
            state.at("finished").type() != Json::Type::Bool ||
            state.at("matched").type() != Json::Type::Bool || !state.at("players").is_array() ||
            state.at("players").array().size() > kMaxPlayers || !state.at("rewards").is_array()) {
            return false;
        }
        m_round = {static_cast<std::int64_t>(state.at("registration").number()),
                   static_cast<std::int64_t>(state.at("matching").number()),
                   static_cast<std::int64_t>(state.at("admission").number()),
                   static_cast<std::int64_t>(state.at("battle").number()),
                   static_cast<std::int64_t>(state.at("end").number()),
                   static_cast<std::int64_t>(state.at("reset").number())};
        if (!(m_round.registration < m_round.matching && m_round.matching < m_round.admission &&
              m_round.admission < m_round.battle && m_round.battle < m_round.end &&
              m_round.end < m_round.reset && m_round.reset - m_round.registration < kWeek)) {
            return false;
        }
        m_started = state.at("started").boolean();
        m_finished = state.at("finished").boolean();
        m_matched = state.at("matched").boolean();
        if (const auto* result = state.get("score");
            result && !array(*result, m_final_score, 0, 3)) {
            return false;
        }
        for (const auto& row : state.at("players").array()) {
            if (!integer(row.at("id"), 1, std::numeric_limits<int>::max()) ||
                !integer(row.at("team"), -1, 2) || !integer(row.at("seconds"), 0, kDay) ||
                !integer(row.at("activity"), 0, 300) || !integer(row.at("skills"), 0, 300) ||
                row.at("left").type() != Json::Type::Bool) {
                return false;
            }
            auto [entry, added] = m_players.try_emplace(row.at("id").as_int());
            if (!added) {
                return false;
            }
            entry->second = {static_cast<TriangularTeam>(row.at("team").as_int()),
                             row.at("seconds").as_int(),
                             row.at("activity").as_int(),
                             row.at("skills").as_int(),
                             0,
                             row.at("left").boolean()};
        }
        for (const auto& row : state.at("rewards").array()) {
            if (!integer(row.at("id"), 1, std::numeric_limits<int>::max()) ||
                !integer(row.at("honor"), 0, 10000) || !integer(row.at("explosive"), 0, 5) ||
                !integer(row.at("expiry"), 0, kMaximumJsonInteger)) {
                return false;
            }
            const auto [entry, added] = m_rewards.try_emplace(
                row.at("id").as_int(),
                TriangularReward{row.at("honor").as_int(),
                                 row.at("explosive").as_int(),
                                 static_cast<std::int64_t>(row.at("expiry").number())});
            if (!added) {
                return false;
            }
        }
        if (m_started && !m_finished &&
            !finish(std::clamp(now, m_round.battle, m_round.end), true)) {
            return false;
        }
        return advance(now);
    }

    bool TriangularBattle::save(const std::vector<HonorGrant>& grants) {
        if (m_revision >= static_cast<std::uint64_t>(kMaximumJsonInteger)) {
            return false;
        }
        Json state;
        state.set_type(Json::Type::Object);
        set_number(state, "revision", m_revision + 1);
        set_number(state, "registration", m_round.registration);
        set_number(state, "matching", m_round.matching);
        set_number(state, "admission", m_round.admission);
        set_number(state, "battle", m_round.battle);
        set_number(state, "end", m_round.end);
        set_number(state, "reset", m_round.reset);
        state.object()["started"].set_boolean(m_started);
        state.object()["finished"].set_boolean(m_finished);
        state.object()["matched"].set_boolean(m_matched);
        auto& score = state.object()["score"];
        score.set_type(Json::Type::Array);
        for (const int points : m_final_score) {
            Json value;
            value.set_number(points);
            score.array().push_back(std::move(value));
        }
        auto& players = state.object()["players"];
        players.set_type(Json::Type::Array);
        for (const auto& [id, player] : m_players) {
            Json row;
            row.set_type(Json::Type::Object);
            set_number(row, "id", id);
            set_number(row, "team", static_cast<int>(player.team));
            set_number(row, "seconds", player.seconds);
            set_number(row, "activity", player.activity);
            set_number(row, "skills", player.skills);
            row.object()["left"].set_boolean(player.left);
            players.array().push_back(std::move(row));
        }
        auto& rewards = state.object()["rewards"];
        rewards.set_type(Json::Type::Array);
        for (const auto& [id, reward] : m_rewards) {
            Json row;
            row.set_type(Json::Type::Object);
            set_number(row, "id", id);
            set_number(row, "honor", reward.honor);
            set_number(row, "explosive", reward.explosive_percent);
            set_number(row, "expiry", reward.expires_at);
            rewards.array().push_back(std::move(row));
        }
        if (!m_store.commit_triangular_battle(m_revision, state, grants)) {
            return false;
        }
        ++m_revision;
        return true;
    }

    void TriangularBattle::credit_time(std::int64_t now) {
        for (auto& [id, player] : m_players) {
            if (player.present_since && now > player.present_since) {
                player.seconds += static_cast<int>(now - player.present_since);
                player.present_since = now;
            }
        }
    }

    bool TriangularBattle::finish(std::int64_t timestamp, bool crash) {
        credit_time(timestamp);
        const auto scores = score();
        constexpr std::array<int, 4> explosive{0, 2, 4, 5};
        std::vector<HonorGrant> grants;
        const auto old_rewards = m_rewards;
        for (const auto& [character, player] : m_players) {
            if (player.left || player.team == TriangularTeam::None ||
                player.seconds < std::max(1, m_rules.minimum_play_seconds) ||
                player.activity < m_rules.minimum_activity ||
                player.skills < m_rules.minimum_skills) {
                continue;
            }
            const int installed = scores[static_cast<std::size_t>(player.team)];
            const int honor =
                crash ? m_rules.crash_draw_honor : 300 + 500 * installed + player.activity * 10;
            if (honor > 0) {
                grants.push_back({"triangular_battle",
                                  std::to_string(m_round.battle),
                                  crash ? "crash_draw" : "settlement",
                                  character,
                                  timestamp,
                                  honor,
                                  0});
            }
            m_rewards[character] = {honor, crash ? 0 : explosive[installed], timestamp + 3600};
        }
        m_final_score = crash ? std::array<int, 3>{} : scores;
        m_finished = true;
        if (!save(grants)) {
            m_finished = false;
            m_final_score = {};
            m_rewards = old_rewards;
            return false;
        }
        return true;
    }

    bool TriangularBattle::match() {
        std::vector<std::int32_t> roster;
        for (const auto& [character, player] : m_players) {
            if (!player.left) {
                roster.push_back(character);
            }
        }
        std::shuffle(roster.begin(), roster.end(), m_random);
        const auto first_team = std::uniform_int_distribution<std::size_t>(0, 2)(m_random);
        for (std::size_t i = 0; i < roster.size(); ++i) {
            m_players.at(roster[i]).team = static_cast<TriangularTeam>((i + first_team) % 3);
        }
        m_matched = true;
        if (!save({})) {
            m_matched = false;
            for (const auto id : roster) {
                m_players.at(id).team = TriangularTeam::None;
            }
            return false;
        }
        return true;
    }

    bool TriangularBattle::advance(std::int64_t now) {
        if (m_started && !m_finished && now >= m_round.end && !finish(m_round.end, false)) {
            return false;
        }
        if (!m_round.registration || now >= m_round.reset) {
            m_round = m_rules.round(now);
            m_players.clear();
            m_matched = false;
            m_started = false;
            m_finished = false;
            m_final_score = {};
            reset_essences();
            for (auto it = m_rewards.begin(); it != m_rewards.end();) {
                if (it->second.expires_at <= now) {
                    it = m_rewards.erase(it);
                } else {
                    ++it;
                }
            }
            if (!save({})) {
                return false;
            }
        }
        const auto current = phase(now);
        if (!m_matched && current >= TriangularPhase::Matching &&
            current < TriangularPhase::Results && !match()) {
            return false;
        }
        if (current == TriangularPhase::Battle) {
            for (std::size_t i = 0; i < m_essences.size(); ++i) {
                auto& essence = m_essences[i];
                if (essence.expires_at && now >= essence.expires_at) {
                    essence = {};
                    essence.altar = static_cast<TriangularTeam>(i);
                }
            }
            if (!m_started || now - m_checkpoint >= 5) {
                credit_time(now);
                m_started = true;
                if (!save({})) {
                    return false;
                }
                m_checkpoint = now;
            }
        }
        return true;
    }

    std::string
    TriangularBattle::register_player(std::int32_t character, int level, std::int64_t now) {
        if (phase(now) != TriangularPhase::Registration) {
            return "Triangular Battle registration is closed.";
        }
        if (character <= 0 || level < m_rules.minimum_level) {
            return "Your character does not meet the minimum level.";
        }
        if (m_players.count(character)) {
            return "You are already registered.";
        }
        if (m_players.size() >= kMaxPlayers) {
            return "This battlefield is full.";
        }
        m_players.try_emplace(character);
        if (!save({})) {
            m_players.erase(character);
            return "Could not save your registration.";
        }
        return {};
    }

    TriangularTeam TriangularBattle::team(std::int32_t character) const {
        const auto it = m_players.find(character);
        return it == m_players.end() || it->second.left ? TriangularTeam::None : it->second.team;
    }

    void TriangularBattle::presence(std::int32_t character, bool present, std::int64_t now) {
        if (team(character) == TriangularTeam::None) {
            return;
        }
        auto& player = m_players.at(character);
        if (present && phase(now) == TriangularPhase::Battle) {
            if (!player.present_since) {
                player.present_since = now;
            }
        } else if (player.present_since) {
            const auto last = std::min(now, m_round.end);
            if (last > player.present_since) {
                player.seconds += static_cast<int>(last - player.present_since);
            }
            player.present_since = 0;
        }
    }

    bool
    TriangularBattle::leave(std::int32_t character, TriangularPosition position, std::int64_t now) {
        if (team(character) == TriangularTeam::None || phase(now) >= TriangularPhase::Results) {
            return false;
        }
        const auto before = m_players.at(character);
        presence(character, false, now);
        m_players.at(character).left = true;
        if (!save({})) {
            m_players.at(character) = before;
            return false;
        }
        drop(character, position, now);
        return true;
    }

    bool TriangularBattle::playing(std::int32_t character, std::int64_t now) const {
        return phase(now) == TriangularPhase::Battle && team(character) != TriangularTeam::None &&
               m_players.at(character).present_since != 0;
    }

    TriangularEssence* TriangularBattle::carried(std::int32_t character) {
        const auto it =
            std::find_if(m_essences.begin(), m_essences.end(), [character](const auto& item) {
                return item.carrier == character;
            });
        return it == m_essences.end() ? nullptr : &*it;
    }

    bool TriangularBattle::take(std::int32_t character, TriangularTeam altar, std::int64_t now) {
        if (!playing(character, now) || altar == TriangularTeam::None || team(character) == altar ||
            carried(character)) {
            return false;
        }
        const auto it =
            std::find_if(m_essences.begin(), m_essences.end(), [altar](const auto& essence) {
                return essence.altar == altar;
            });
        if (it == m_essences.end()) {
            return false;
        }
        *it = {};
        it->carrier = character;
        it->expires_at = now + m_rules.essence_seconds;
        return true;
    }

    bool TriangularBattle::pick_up(std::int32_t character, std::size_t index, std::int64_t now) {
        if (!playing(character, now) || index >= m_essences.size() || carried(character)) {
            return false;
        }
        auto& essence = m_essences[index];
        if (!essence.dropped || now >= essence.expires_at) {
            return false;
        }
        essence.carrier = character;
        essence.dropped.reset();
        return true;
    }

    bool TriangularBattle::install(std::int32_t character, TriangularTeam altar, std::int64_t now) {
        if (!playing(character, now) || team(character) != altar) {
            return false;
        }
        auto* essence = carried(character);
        if (!essence || now >= essence->expires_at) {
            return false;
        }
        *essence = {};
        essence->altar = altar;
        essence->installed = true;
        activity(character, 10, false, now);
        return true;
    }

    void
    TriangularBattle::drop(std::int32_t character, TriangularPosition position, std::int64_t now) {
        if (auto* essence = carried(character)) {
            essence->carrier = 0;
            if (now < essence->expires_at && m_rules.contains(position)) {
                essence->dropped = position;
            } else {
                const auto origin = essence - m_essences.data();
                *essence = {};
                essence->altar = static_cast<TriangularTeam>(origin);
            }
        }
    }

    void
    TriangularBattle::activity(std::int32_t character, int points, bool skill, std::int64_t now) {
        if (!playing(character, now)) {
            return;
        }
        auto& player = m_players.at(character);
        player.activity = std::clamp(player.activity + points, 0, 300);
        if (skill) {
            player.skills = std::min(player.skills + 1, 300);
        }
    }

    void TriangularBattle::reset_essences() {
        for (std::size_t i = 0; i < m_essences.size(); ++i) {
            m_essences[i] = {};
            m_essences[i].altar = static_cast<TriangularTeam>(i);
        }
    }

    const std::array<TriangularEssence, 3>& TriangularBattle::essences() const {
        return m_essences;
    }

    std::array<int, 3> TriangularBattle::score() const {
        if (m_finished) {
            return m_final_score;
        }
        std::array<int, 3> result{};
        for (const auto& essence : m_essences) {
            if (essence.installed && essence.altar != TriangularTeam::None) {
                ++result[static_cast<std::size_t>(essence.altar)];
            }
        }
        return result;
    }

    TriangularReward TriangularBattle::reward(std::int32_t character) const {
        const auto it = m_rewards.find(character);
        return it == m_rewards.end() ? TriangularReward{} : it->second;
    }
}

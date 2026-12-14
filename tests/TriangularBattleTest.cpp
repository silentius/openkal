/*
 * OpenKal - an open source KalOnline client and server.
 * Copyright (C) 2026 OpenKal contributors
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "openkal/platform/Json.h"
#include "openkal/protocol/PacketReader.h"
#include "openkal/protocol/Pvp.h"
#include "openkal/server/Honor.h"
#include "openkal/server/TriangularBattle.h"

#include <algorithm>
#include <array>
#include <iostream>
#include <stdexcept>
#include <vector>

namespace {
    using namespace openkal::server;
    using openkal::platform::Json;

    void require(bool condition, const char* message) {
        if (!condition) {
            throw std::runtime_error(message);
        }
    }

    class Store final : public ITriangularBattleStore {
      public:
        Store() {
            m_state.set_type(Json::Type::Object);
            m_state.object()["revision"].set_number(0);
        }

        bool load_triangular_battle(Json& state) override {
            state = m_state;
            return true;
        }

        bool commit_triangular_battle(std::uint64_t revision,
                                      const Json& state,
                                      const std::vector<HonorGrant>& grants) override {
            if (m_fail || revision != m_revision) {
                return false;
            }
            ++m_revision;
            m_state = state;
            m_awards.insert(m_awards.end(), grants.begin(), grants.end());
            return true;
        }

        void fail(bool should_fail) {
            m_fail = should_fail;
        }

        const std::vector<HonorGrant>& awards() const {
            return m_awards;
        }

      private:
        Json m_state;
        std::uint64_t m_revision = 0;
        bool m_fail = false;
        std::vector<HonorGrant> m_awards;
    };

    TriangularRules test_rules() {
        TriangularRules rules;
        std::string error;
        require(rules.load(OPENKAL_REPO_ROOT "/server/triangular_battle.example.json", error),
                "published template must load without deployment data");
        require(!rules.enabled && rules.minimum_level == 70, "template opt-in and level floor");
        rules.enabled = true;
        rules.registration_seconds = 20;
        rules.matching_seconds = 10;
        rules.admission_seconds = 10;
        rules.battle_seconds = 60;
        rules.results_seconds = 5;
        rules.minimum_play_seconds = 20;
        rules.essence_seconds = 10;
        rules.crash_draw_honor = 350;
        rules.bounds = {1, 1, 1000, 1000};
        return rules;
    }

    void regular_round() {
        const auto rules = test_rules();
        const auto round = rules.round(1800000000);
        Store store;
        TriangularBattle battle(rules, store, 77);
        require(battle.restore(round.registration - 1), "load idle schedule");
        require(battle.phase(round.registration - 1) == TriangularPhase::Idle, "idle boundary");
        require(!battle.register_player(1, 70, round.registration - 1).empty(),
                "reject early entry");
        require(!battle.register_player(1, 69, round.registration).empty(), "minimum level");
        store.fail(true);
        require(!battle.register_player(1, 70, round.registration).empty(),
                "failed registration rolls back");
        store.fail(false);
        for (int id = 1; id <= 90; ++id) {
            require(battle.register_player(id, 70, round.registration).empty(), "register");
        }
        require(!battle.register_player(1, 70, round.registration).empty(), "duplicate entry");
        require(!battle.register_player(91, 70, round.registration).empty(), "overflow denied");
        require(battle.advance(round.matching), "match roster");
        std::array<int, 3> sizes{};
        for (int id = 1; id <= 90; ++id) {
            ++sizes[static_cast<std::size_t>(battle.team(id))];
        }
        require(sizes == std::array<int, 3>{30, 30, 30}, "balanced capped teams");
        require(battle.phase(round.admission) == TriangularPhase::Admission, "admission boundary");
        require(battle.advance(round.battle), "battle starts");
        const auto home = battle.team(1);
        const auto enemy = static_cast<TriangularTeam>((static_cast<int>(home) + 1) % 3);
        const auto third = static_cast<TriangularTeam>((static_cast<int>(home) + 2) % 3);
        for (int id = 1; id <= 3; ++id) {
            battle.presence(id, true, round.battle);
        }
        require(!battle.take(1, home, round.battle + 1), "cannot steal own altar");
        require(battle.take(1, enemy, round.battle + 1), "take opposing essence");
        require(!battle.take(1, third, round.battle + 1), "one essence per carrier");
        require(!battle.install(1, enemy, round.battle + 2), "reject install on enemy altar");
        battle.drop(1, {0, 20, 20, 0}, round.battle + 3);
        require(battle.pick_up(1, static_cast<std::size_t>(enemy), round.battle + 9),
                "reacquire drop");
        require(!battle.install(1, home, round.battle + 11), "original expiry survives pickup");
        require(battle.advance(round.battle + 11), "expired objective returns");
        require(battle.take(1, enemy, round.battle + 12), "take returned essence");
        require(battle.install(1, home, round.battle + 13), "install valid objective");
        require(battle.score()[static_cast<std::size_t>(home)] == 1, "installed essence scores");
        require(battle.leave(2, {0, 20, 20, 0}, round.battle + 40), "voluntary leave");
        battle.presence(3, false, round.battle + 15);
        store.fail(true);
        require(!battle.advance(round.end), "failed settlement is surfaced");
        require(store.awards().empty(), "failed settlement grants nothing");
        store.fail(false);
        require(battle.advance(round.end) && battle.advance(round.end + 1), "retry settlement");
        require(store.awards().size() == 1 && store.awards()[0].character_id == 1 &&
                    store.awards()[0].honor_points == 900,
                "only eligible character gets base, tier and activity");
        const auto reward = battle.reward(1);
        require(reward.explosive_percent == 2 && reward.expires_at == round.end + 3600,
                "one hour reward");
        TriangularBattle restored(rules, store, 2);
        require(restored.restore(round.end + 2) && restored.reward(1).explosive_percent == 2 &&
                    store.awards().size() == 1,
                "completed match and reward survive restart without duplicate credit");
    }

    void crash_round() {
        const auto rules = test_rules();
        const auto round = rules.round(1800000000);
        Store store;
        {
            TriangularBattle battle(rules, store, 42);
            require(battle.restore(round.registration), "restore scheduled round");
            require(battle.register_player(1, 70, round.registration).empty() &&
                        battle.register_player(2, 70, round.registration).empty(),
                    "register before crash");
            require(battle.advance(round.battle), "battle starts");
            battle.presence(1, true, round.battle);
            require(battle.advance(round.battle + 25), "checkpoint attendance");
        }
        TriangularBattle restored(rules, store, 15);
        require(restored.restore(round.battle + 28) &&
                    restored.phase(round.battle + 28) == TriangularPhase::Results,
                "interrupted combat settles as draw");
        require(store.awards().size() == 1 && store.awards()[0].reason == "crash_draw" &&
                    store.awards()[0].honor_points == 350,
                "draw award respects attendance and uses configured amount");
        TriangularBattle retried(rules, store, 16);
        require(retried.restore(round.battle + 30) && store.awards().size() == 1,
                "draw is replay-safe");
    }

    void statuses() {
        namespace protocol = openkal::protocol;
        protocol::TriangularStatus status{2, 123, {1, 0, 2}, {}};
        status.carriers[1] = {23, 100, 200};
        auto packet = protocol::frame_triangular_status(status);
        protocol::TriangularStatus decoded;
        constexpr int header = 3;
        require(protocol::parse_triangular_status(
                    packet.data() + header, packet.size() - header, decoded) &&
                    decoded.team == 2 && decoded.score == status.score &&
                    decoded.carriers[1].player_id == 23,
                "scoreboard and marker serialization");
        require(!protocol::parse_triangular_status(
                    packet.data() + header, packet.size() - header - 1, decoded),
                "truncated scoreboard rejected");
        protocol::PvpStatus relation{
            123, protocol::PvpRelation::Enemy, true, false, false, false, 3};
        packet = protocol::frame_pvp_status(relation);
        relation = {};
        require(
            protocol::parse_pvp_status(packet.data() + header, packet.size() - header, relation) &&
                relation.battlefield_team == 3 && relation.attackable,
            "faction combat presentation");
    }
}

int main() {
    try {
        regular_round();
        crash_round();
        statuses();
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}

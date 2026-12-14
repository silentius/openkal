/*
 * OpenKal - an open source KalOnline client and server.
 * Copyright (C) 2026 OpenKal contributors
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#pragma once

#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <random>
#include <string>
#include <vector>

namespace openkal::platform {
    class Json;
}

namespace openkal::server {
    struct HonorGrant;

    /** Transaction boundary for match recovery and settlement. */
    class ITriangularBattleStore {
      public:
        virtual ~ITriangularBattleStore() = default;

        /** @param state Destination for the revisioned document. @return True on successful read. */
        [[nodiscard]] virtual bool load_triangular_battle(platform::Json& state) = 0;

        /** Commits the battlefield state and its Honor settlement together.
         * @param expected_revision Revision the caller loaded.
         * @param state Updated revisioned document.
         * @param awards Replay-safe Honor grants.
         * @return True on successful commit.
         */
        [[nodiscard]] virtual bool
        commit_triangular_battle(std::uint64_t expected_revision,
                                 const platform::Json& state,
                                 const std::vector<HonorGrant>& awards) = 0;
    };

    /** Weekly match phases. */
    enum class TriangularPhase { Idle, Registration, Matching, Admission, Battle, Results };

    /** Playable factions in score order. */
    enum class TriangularTeam : int { None = -1, Human, Demon, Doggebi };

    /** Temporary battlefield effects. */
    enum class TriangularBuff {
        Speed,
        Attack,
        Defense,
        HealArea,
        Regenerate,
        Heal,
        Survive,
        Precision,
        Teleport
    };

    /** A map location in server coordinates. */
    struct TriangularPosition {
        int map = 0;
        int x = 0;
        int y = 0;
        int z = 0;
    };

    /** Immutable schedule boundaries for one round, in Unix seconds. */
    struct TriangularRound {
        std::int64_t registration = 0;
        std::int64_t matching = 0;
        std::int64_t admission = 0;
        std::int64_t battle = 0;
        std::int64_t end = 0;
        std::int64_t reset = 0;
    };

    /** Temporary stat bonuses granted after an acknowledged respawn. */
    struct TriangularRespawnBlessing {
        int duration_seconds = 10;
        int defense_bonus = 100;
        int resistance_bonus = 100;
        int max_hp_bonus = 400;
    };

    /** Server-owned settings and deployment layout. */
    struct TriangularRules {
        bool enabled = false;
        int utc_offset_minutes = 540;
        int weekday = 3;
        int registration_minute = 60;
        int registration_seconds = 5400;
        int matching_seconds = 600;
        int admission_seconds = 1200;
        int battle_seconds = 1800;
        int results_seconds = 180;
        int minimum_level = 70;
        int minimum_play_seconds = 1200;
        int respawn_seconds = 10;
        TriangularRespawnBlessing respawn_blessing;
        int essence_seconds = 300;
        int buff_interval_seconds = 180;
        int buff_radius = 192;
        int crash_draw_honor = 300;
        int minimum_activity = 0;
        int minimum_skills = 0;

        int manager_index = 0;
        int dropped_essence_item = 0;
        std::array<int, 3> altar_indices{};
        std::array<TriangularPosition, 3> camps{};
        std::array<int, 4> bounds{};

        /** Loads and validates private JSON.
         * @param path Runtime configuration file.
         * @param error Validation or read error.
         * @return True when the configuration was loaded.
         */
        [[nodiscard]] bool load(const std::string& path, std::string& error);

        /** Finds the running or next round.
         * @param now Current Unix seconds.
         * @return Phase boundaries.
         */
        [[nodiscard]] TriangularRound round(std::int64_t now) const;

        /** Checks the arena rectangle.
         * @param position Position in server coordinates.
         * @return True inside the arena.
         */
        [[nodiscard]] bool contains(TriangularPosition position) const;
    };

    /** The server-owned placement and possession of one team's essence. */
    struct TriangularEssence {
        TriangularTeam altar = TriangularTeam::None;
        std::int32_t carrier = 0;
        std::optional<TriangularPosition> dropped;
        std::int64_t expires_at = 0;
        bool installed = false;
    };

    /** Final award for display and the timed Explosive Blow bonus. */
    struct TriangularReward {
        int honor = 0;
        int explosive_percent = 0;
        std::int64_t expires_at = 0;
    };

    /** One scheduled Triangular Battle and its authoritative roster. */
    class TriangularBattle {
      public:
        /** Initializes a match coordinator.
         * @param rules Server-owned rules.
         * @param store Dedicated database.
         * @param random_seed Seed for team assignment.
         */
        TriangularBattle(TriangularRules rules,
                         ITriangularBattleStore& store,
                         std::uint32_t random_seed);

        /** Restores the roster, result and crash settlement.
         * @param now Current Unix seconds.
         * @return True on successful recovery.
         */
        [[nodiscard]] bool restore(std::int64_t now);

        /** Advances schedule, commits settlement and checks expiry.
         * @param now Current Unix seconds.
         * @return True on successful advancement.
         */
        [[nodiscard]] bool advance(std::int64_t now);

        /** @return Configured mode rules. */
        [[nodiscard]] const TriangularRules& rules() const;

        /** @return Boundaries for the current or upcoming round. */
        [[nodiscard]] TriangularRound round() const;

        /** @param now Current Unix seconds.
         * @return Active phase.
         */
        [[nodiscard]] TriangularPhase phase(std::int64_t now) const;

        /** Registers a character during the registration window.
         * @param character Persistent character ID.
         * @param level Character level.
         * @param now Current Unix seconds.
         * @return Empty on success, otherwise a player-facing reason.
         */
        [[nodiscard]] std::string
        register_player(std::int32_t character, int level, std::int64_t now);

        /** @param character Persistent character ID.
         * @return Assigned team, or None for a character outside the eligible roster.
         */
        [[nodiscard]] TriangularTeam team(std::int32_t character) const;

        /** Records time actually spent on the battlefield.
         * @param character Persistent character ID.
         * @param present True when present, connected and transferred.
         * @param now Current Unix seconds.
         */
        void presence(std::int32_t character, bool present, std::int64_t now);

        /** Removes a character from play and forfeits their reward.
         * @param character Persistent character ID.
         * @param position Location at departure.
         * @param now Current Unix seconds.
         * @return True when the change was committed.
         */
        [[nodiscard]] bool
        leave(std::int32_t character, TriangularPosition position, std::int64_t now);

        /** Attempts to take an essence from an altar.
         * @param character Persistent character ID.
         * @param altar Team owning the clicked altar.
         * @param now Current Unix seconds.
         * @return True when an essence was taken.
         */
        [[nodiscard]] bool take(std::int32_t character, TriangularTeam altar, std::int64_t now);

        /** Attempts to pick up a dropped essence.
         * @param character Persistent character ID.
         * @param essence Index of the essence.
         * @param now Current Unix seconds.
         * @return True when the objective was picked up.
         */
        [[nodiscard]] bool pick_up(std::int32_t character, std::size_t essence, std::int64_t now);

        /** Installs the character's carried essence.
         * @param character Persistent character ID.
         * @param altar Team owning the clicked altar.
         * @param now Current Unix seconds.
         * @return True when the objective was installed.
         */
        [[nodiscard]] bool install(std::int32_t character, TriangularTeam altar, std::int64_t now);

        /** Drops the objective on defeat or disconnect.
         * @param character Persistent character ID.
         * @param position Location of the drop.
         * @param now Current Unix seconds.
         */
        void drop(std::int32_t character, TriangularPosition position, std::int64_t now);

        /** Records a successful, validated action.
         * @param character Persistent character ID.
         * @param points Activity gained.
         * @param skill Whether the action used a skill.
         * @param now Current Unix seconds.
         */
        void activity(std::int32_t character, int points, bool skill, std::int64_t now);

        /** @return Current state of the three essences in origin order. */
        [[nodiscard]] const std::array<TriangularEssence, 3>& essences() const;

        /** @return Score of each team, in faction order. */
        [[nodiscard]] std::array<int, 3> score() const;

        /** @param character Persistent character ID.
         * @return Latest valid reward for this character. */
        [[nodiscard]] TriangularReward reward(std::int32_t character) const;

      private:
        struct Player {
            TriangularTeam team = TriangularTeam::None;
            int seconds = 0;
            int activity = 0;
            int skills = 0;
            std::int64_t present_since = 0;
            bool left = false;
        };

        [[nodiscard]] bool save(const std::vector<HonorGrant>& grants);
        [[nodiscard]] bool finish(std::int64_t timestamp, bool crash);
        [[nodiscard]] bool match();
        [[nodiscard]] bool playing(std::int32_t character, std::int64_t now) const;
        [[nodiscard]] TriangularEssence* carried(std::int32_t character);
        void reset_essences();
        void credit_time(std::int64_t now);

        TriangularRules m_rules;
        ITriangularBattleStore& m_store;
        std::mt19937 m_random;
        TriangularRound m_round{};
        std::uint64_t m_revision = 0;
        std::int64_t m_checkpoint = 0;
        bool m_matched = false;
        bool m_started = false;
        bool m_finished = false;
        std::map<std::int32_t, Player> m_players;
        std::map<std::int32_t, TriangularReward> m_rewards;
        std::array<TriangularEssence, 3> m_essences{};
        std::array<int, 3> m_final_score{};
    };
}

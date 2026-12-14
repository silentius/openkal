# Castle War and Triangular Battle implementation plan

Source review as of 2026-12-14. The scope covers the existing Castle War and the
new Triangular Battle mode. The other GameAgit PvP guides identify future modes
with their own rules. The two modes in this plan share server integration where
they need the same behavior.

The table below records the starting point. See the [Triangular Battle
operator guide](TriangularBattle.md) for the implemented event and deployment
policy. The [Castle War operator guide](CastleWar.md) covers the cenotaph and
opponent aliases. The renewed siege, the treasury and original-map acceptance
remain follow-up work.

## Verified baseline

| Area | OpenKal today | Work to complete |
| --- | --- | --- |
| Castle War scheduling and entry | Dedicated multiplayer with guilds and PostgreSQL. The disabled deployment template uses UTC+9, level 70, Friday declaration, Saturday preparation, and Sunday 00:50–01:00 admission followed by battle until 02:00. Guard and Master actions, defender enrollment, guild alliances and test simulation already run through MainSvr. | Verify ordinary NPC entry and the original deployment layout. Add the public castle-owner display and document the full route. |
| Castle War scoring | Four standards, 50/30/30/30 points, ten-minute capture unlock, five-minute continuous hold win, and defense on a score tie. Castle lord selection uses the winning side's alliance flag control, kills and average participant level. | Cover edge cases and retain the documented four-flag rules while adding support for the announced renewal. |
| Castle War combat | Faction attack and support rules, enemy party restrictions, camp respawn, reconnect and spawn protection exist. Client target HP and overhead names still use the real name for an unmasked opponent. The siege buff uses the individual attacker's integer kill/death percentage. | Close the name disclosure paths and verify the official buff inputs before changing behavior. |
| Castle War economics and Honor | Merchant offer and purchase paths use the configured 95/100/110% policy. Successful defenses and a separate multiplier are calculated. The purchase price path applies the policy percentage. The manager dialog exposes policy selection. Castle Honor and shared Honor already settle with round completion. | Verify the intended owner revenue, collection and reset behavior. Complete the treasury workflow and test ledger mutations. |
| Triangular Battle | No mode entry point was found in the checked MainSvr, protocol, client, NPC or dialog source. The PvP combat and visibility paths, server clock notices, PostgreSQL and shared Honor provide integration points. | Implement the full match lifecycle, objectives, participant views and settlement. |

Repository references include [Castle War](CastleWar.md), the
[deployment template](../server/castle_war.example.json),
[CastleWarService](../libs/server/src/CastleWarService.cpp),
[MainSvr host](../libs/server/src/Host.cpp),
[client presentation](../client/src/ClientSession.cpp) and
[Honor event integration](Honor.md#event-integration).

## 1. Confirm the rules and release targets

- **Castle War schedule and scores.** Keep the four-flag rules documented above
  for existing deployments. Treat faction victory and castle lord selection as
  two decisions. Check exact ties, a vacant castle, no attackers, a contested
  flag breaking the hold and deadline equality. Keep 7,000/3,000/300 base Honor
  and the 2,000 flag, 150 kill and 4,000 activity caps as the reference for this
  ruleset. Document the existing local activity weights, threshold and tiebreak
  where the guide leaves them open. [Castle Siege guide](https://gameagit.com/kalonline/Castle)
- **Castle War buff and tax.** The buff table overlaps at 190, and its example
  gives 75 for two kills and four deaths. The guide refers to the attacking side,
  while the implementation calculates per player. Verify scope, formula,
  recipients and boundary behavior before replacing the current calculation.
  Preserve the repository's existing PvP isolation when composing any verified
  Yeoiju PvP stats with the siege modifier. The tax section describes up to ten
  successful defenses and up to twice the tax. Verify what receives the
  multiplier, how revenue accrues and who can withdraw it. [Castle Siege guide](https://gameagit.com/kalonline/Castle)
- **Castle Siege renewal.** The notice for December 17, 2026 announces five flags,
  interruptible three-second captures, ten seconds of post-capture immunity,
  destructible enemy flags and forced relocation after a minute in the safe
  zone. It also announces a PvP-wide reward gate of 100 activity points and a
  minimum number of skill uses. Plan the renewed behavior as a selectable ruleset
  with rules frozen per round. Confirm the fifth flag's value and position,
  scoring and early-win rules, capture versus destruction transitions, valid
  relocation points and the skill threshold from final patch notes or observed
  behavior before enabling it. [Renewal notice](https://gameagit.com/kalonline/noticeView/4784/1)
- **Triangular Battle schedule.** Wednesday registration 01:00–02:30, matching
  02:30–02:40 and admission 02:40–03:00. Use UTC+9 as the proposed deployment
  clock. The guide's timetable ends at 03:33 and its prose gives 30 minutes of
  fighting. Configure combat and settlement deadlines independently. Test
  03:00–03:30 combat with a 03:33 teardown as a provisional interpretation and
  verify the actual split before production. Award immediately when the match
  ends. [Triangular Battle guide](https://gameagit.com/kalonline/TB) · [January 2026 reward update](https://gameagit.com/updateView/3065/1)
- **Triangular Battle open rules.** Confirm overflow and minimum attendance,
  the altar and slot counts and whether installed essences can be stolen again,
  floor pickup and expiry behavior, tied rankings, crash-draw reward amounts,
  activity weights, and random-buff targets and ranges. Recommended initial
  OpenKal policies for synthetic tests are one field capped at 90, one essence
  per carrier, a five-minute deadline from theft that survives dropping and
  re-pickup, and shared placement for tied teams. Resolve departures and
  reconnect explicitly. The published crash policy awards draw rewards for
  Triangular Battle. [Triangular Battle guide](https://gameagit.com/kalonline/TB) · [September 2026 crash update](https://gameagit.com/updateView/3098/1)
- **External data.** The reported `InitBattleField.dat` and the mapping of
  indices 1–3 were unavailable in the checked workspace. Treat the described
  wait, before, start, end and reset fields as leads. Use an OpenKal-owned
  schedule and synthetic fixtures. Deployment map, spawn and NPC data belong
  in private runtime configuration with provenance for any redistributable
  data. A legacy reader would require a separately defined format and scope.

## 2. Finish the current Castle War and prepare the renewal

1. Complete the private layout and test the Guard, Master, both camps, east
   and west gate transfers, physical gate access, Black Crow interactions,
   exit and all standard placements on the deployed map. Use the existing
   NPC range checks. Add the castle lord cenotaph display and verify which
   declaration or participation actions it exposes. [Existing deployment checklist](CastleWar.md#follow-up-work-for-the-original-castle) · [Castle lord cenotaph](https://gameagit.com/kalonline/CastleMonument)
2. Extend the existing viewer-specific PvP status and player presentation.
   Send a public battlefield identity for each hostile observer. Check spawn
   and refresh packets, nameplates, guild and title labels, target HP, chat
   bubbles, battle feed and party requests. Cover opponent-name hiding at the
   server boundary and the October rule limiting skill-sourced activity to ten
   points. [October 2026 siege update](https://gameagit.com/updateView/3101/1)
3. Keep policy prices and treasury credits distinct. After the economic rules
   are confirmed, connect the configured merchant transactions and owner-only
   withdrawal to PostgreSQL. Persist owner, policy, defense count and treasury.
   Commit purchase, money and credit together. Settle the ownership transition
   and treasury reset with the round. Cover neutral pricing, defenses zero
   through ten, owner change, retry and simulation isolation. Keep the existing
   Honor transaction and use an explicit rule for any Reward Points.
4. Version the castle config and persisted objective representation before
   introducing a fifth slot. Load existing four-slot state, preserve owner and
   Honor, and activate a changed ruleset on the next round. Add capture progress
   and cancellation, temporary objective protection, destruction, safe-zone
   dwell and validated relocation, and expose progress through the siege HUD.
   Verify effects of death, movement, simultaneous interactions and restart.

## 3. Build Triangular Battle end to end

1. **Rules and operations.** Add a dedicated rules and match service following
   the existing `CastleWarRules` / `CastleWarService` integration. Load an
   opt-in private config through `ServerStartupConfig` and validate schedule,
   arena bounds, manager, camps, altars, buff areas and return coordinates in
   MainSvr. Give every round a stable ID from its scheduled start. Run
   registration, matching, admission, battle, settlement and cleanup from
   the server tick. Publish countdowns through `ClockSync` and typed status
   through the match protocol. Keep a test clock and deterministic random
   source for shortened Test Players runs.
2. **Registration and transfer.** Register through the manager at level 70+.
   Deduplicate per character and round. Randomly shuffle the eligible roster
   and distribute it evenly across Human, Demon and Doggebi, at most 30 per team
   and 90 per field. Save assignment and return position before moving players.
   Support manual entry and automatic movement at the start for connected,
   eligible players. Define behavior for offline players and transfers already
   in progress. Fence movement, teleport, reconnect and respawn by round and
   arena. Block town travel during play and provide an explicit leave action.
3. **Combat and presentation.** Plug match membership into MainSvr's attack,
   support, defeat and respawn decisions. Verify direct strikes, targeted
   skills, delayed hits, area attacks and healing. Scope them to the same
   match. Automatically revive at the team camp without consuming an item.
   Keep battlefield defeat separate from Assassin and duel penalties. Add
   blue/yellow/red identity, enemy anonymity, `%` team chat, carrier markers
   above characters and on the minimap, and restoration at exit. Scope every
   published view and chat message to authorized recipients.
4. **Objectives.** Model essences as server-owned match objects with a home
   altar, carrier, dropped position, installation slot and deadline. Validate
   phase, team, distance, capacity and current ownership on every action.
   Drop on death, return to origin at expiry and resolve disconnect or exit
   explicitly. Score the final installed essences. Serialize competing actions
   so simultaneous pickup, death, install and timeout cannot duplicate an
   essence or produce a second score. Clear objectives at round end.
5. **Buffs and settlement.** Schedule buff announcements five seconds before
   each three-minute tick. Implement the nine documented effects through the
   existing movement, combat, vital and transfer paths. Keep one active field
   buff per recipient and clear temporary effects on departure or settlement.
   Count at least 20 minutes of eligible battle participation and exclude
   voluntary quitters. Pay 300 base Honor plus the team's 500/1,000/1,500
   tier for one/two/three essences and up to 3,000 from activity. Implement the
   one-hour Explosive Blow rewards for qualifying teams. Apply the published
   crash-draw outcome after a server crash during battle. Commit eligibility,
   result, Honor and a durable grant for any item or buff on a stable round and
   character key. Use the existing Honor grant validation and refresh. Test
   retries, duplicate settlement, full inventory and interrupted delivery.
   [Triangular Battle guide](https://gameagit.com/kalonline/TB) · [Honor event integration](Honor.md#event-integration)
6. **Client and deployment.** Add a manager dialog, registration and entry
   state, a timer and three-team score, objective markers, leave action and
   result with an Honor breakdown. Use `openkal.ui/v1`, FreeType, and the
   existing minimap and `NetClient` patterns. Validate protocol payloads and
   client capability at entry. Document bindings and actions with the existing
   UI catalog. Ship an example config with disabled gameplay and synthetic
   map fixtures. Validate the real arena and NPC positions on the deployed
   client before enabling scheduled rounds.
   [UI template](ui/TEMPLATE.md) · [UI vocabulary](ui/VARIABLES.md)

## 4. Verification and rollout

| Layer | Acceptance checks |
| --- | --- |
| Rules and service | All schedule boundaries and weekly rollover under a fixed UTC offset. Castle capture, late hold, both victory decisions, scoring ties, buffs and both rulesets. Triangular Battle level 69/70, 30/90/91 placements, no-shows, auto-entry, essence races and expiry, buff timing, 20-minute eligibility, tie results and reward caps. |
| MainSvr and PostgreSQL | Extend `castle_war`, `castle_war_rules`, `castle_war_server`, `pvp_server` and the guild/Honor store coverage. Add a synthetic Triangular Battle integration test with real socket clients across three teams. Exercise cross-mode isolation, aborts, restart during battle and crash-draw, restart after settlement, offline return, and exactly-once grants. |
| Client and real maps | Verify anonymity and cleanup from every team's view, packet ordering and reconnect snapshots, allied chat, marker visibility, dialog and HUD rendering. Run Castle War through the ordinary weekly path and a Test Players simulation. Run one full scheduled Triangular Battle and an interrupted round. Record the layout, build and results. |

Land the Castle War corrections and deployment verification first. Reuse the
combat, visibility, clock and settlement integration for Triangular Battle.
Enable Triangular Battle and the renewed Castle War rules independently after
their rule decisions, synthetic tests and deployed-map acceptance runs pass.

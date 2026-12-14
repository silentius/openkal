# Triangular Battle

Triangular Battle runs on authenticated dedicated servers with PostgreSQL.
Copy [triangular_battle.example.json](../server/triangular_battle.example.json)
beside the private server configuration. Set `"triangular_battle_file": "triangular_battle.json"`
in `server.json`. Fill in the deployed NPC, item and map values before enabling
the event. The example is disabled.

## Deployment and play

- The manager is a regular NPC outside the arena. Put three altar NPCs and
  their respective camps inside the arena in Human, Demon and Doggebi order.
  Positions are `[map, x, y, z]` in server coordinates. Bounds are
  `[min_x, min_y, max_x, max_y]` on the camps' common map. Reserve that area
  for the event. An existing item definition provides the visual for a dropped
  essence. Picking it up updates the match objective.
  Supply a server map-catalog entry for a nonzero arena map. For an outdoor
  arena, use its logical map ID and the cells that contain the playable arena.
- The default Wednesday schedule uses UTC+9. Registration opens at 01:00,
  teams are matched at 02:30, admission opens at 02:40 and fighting starts at
  03:00. The default assumes fighting ends at 03:30 and resets the arena
  display at 03:33. Set the combat and results durations independently.
- Level 70+ characters register at the manager. Up to 90 players are randomly
  allocated across the three factions. Admitted players can enter manually
  and connected eligible characters are transferred at the start. A character
  who reconnects during battle can return to their faction's camp.
- Use an enemy altar to take an essence and your own altar to install it.
  Defeat or disconnect drops an essence. The five-minute timer continues
  while the essence is on the ground, and expiry sends it home. An essence
  can be stolen from an opposing altar after it has already been installed.
  Successfully reclaiming and installing your faction's essence also scores.
- The HUD shows the standings, timer, and locations of essence carriers.
  Use `%` for team chat, `/triangular` for current schedule and score, and
  `/triangular leave` to return early and forfeit rewards.
- After a respawn transfer is acknowledged, OpenKal grants a ten-second
  blessing. The defaults add 100 melee and ranged defense, 100 raw points to
  each resistance, and 400 maximum HP. The revived player starts at the boosted
  maximum and can fight or interact with essences immediately. When the blessing
  expires, HP above the normal maximum is removed. Set the duration and bonuses
  in `rules.respawn_blessing`. A duration of `0` disables the blessing.

## Reward and recovery policies

The default minimum is 20 minutes in the arena during battle. Eligible
participants receive 300 Honor, plus 500 per installed essence at the end,
plus activity Honor capped at 3,000. The 2%, 4% or 5% Explosive Blow chance
bonus is applied directly for one hour and survives reconnect. The server
commits the final score, Honor and timed reward together. Reward Points are
separate from this event's Honor.

The contribution weights, arena layout, live buff selection and draw amount
are OpenKal policy. Timed participation and activity are checkpointed every
five seconds during battle. When an active round is restored after interruption,
the server closes it as a draw and credits eligible participants using the last
checkpoint. Operators may configure the minimum activity and skill counts.
The example preserves the older participation rules while the announced
December PvP-wide skill threshold is being confirmed.

Public behavior references were consulted on December 14, 2026. Runtime
layout data is supplied separately. [Triangular Battle guide](https://gameagit.com/kalonline/TB) · [January 2026 reward update](https://gameagit.com/updateView/3065/1) · [September 2026 crash update](https://gameagit.com/updateView/3098/1)

# Sabak gameplay layer (levels, missions, AI, LAN)

**Levels** – use the normal scene editor. Naming convention (no format change):
- `zone:<id>` = trigger area (box; position/scale/yaw), `spawn:start` = where the player starts in Play mode.
- Enemies are entities named `enemy*`.

**Missions** – file `level.sabakmission` in the project folder (one rule per line):
```
goal reach exit Reach the exit          # player inside zone:exit
goal collect coin 3 Collect 3 coins     # entities named coin* within 1.2 m are collected
goal survive 60 Survive one minute
goal defeat enemy Defeat all enemies
lose caught 1.2                         # an enemy* within 1.2 m
lose time 120
lose fall -5
```
Progress is saved to `progress.sabak` when you press Stop and loaded when you press Play.

**AI blocks** (Behavior blocks): *Chase (pathfind)* – A* around walls; *Guard (sight+hearing)* – 60° sight cone with line of sight, hears running within half the sight range, chases the last known position, gives up after 5 s and walks home.

**LAN** – file `level.sabaknet`: `host`, `join auto` (finds the host on the Wi-Fi) or `join 192.168.x.x`. The player entity is owned by each device; names must match in every copy of the level. UDP port 47777.

Tests (desktop): `core/tests/gametest.cpp`, `aitest.cpp`, `nettest.cpp`.

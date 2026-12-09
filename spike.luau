-- x3GPS spike: finds out what decides the route the map's GPS draws, and whether a script can change it.
-- Runs ACTION once, on the first tick after this file is saved: VISE reloads it, so no key is needed.
-- Signatures are the handlers' in our own dump (build 1.0.2.1). Names starting with "_" are community
-- guesses, so what a native really does is what the game shows, not what it is called.
--
-- Read from the dump before any run:
-- * There are two GPS settings, ids 0 and 1; any other id is ignored. Each is an i32 override over a
--   default from the game's own config. The game tests setting 0 against the value 2 in one place.
-- * A route slot is an index into an array with no bounds check: only 0..2 are tried here (the count
--   is a guess from the older games), and a wrong one may read rubbish or crash.
-- * The scripted route natives (_INIT_SCRIPTED_GPS_ROUTE_PARAMS/_SETTINGS, _START_SCRIPTED_GPS_ROUTE)
--   and _GET_POINT_OF_ROUTE_IN_GPS_SLOT take pointers, which a .luau script cannot make: they need
--   an .asi. The params struct holds a 32-bit flag word, the likely home of "legal roads only".
--
-- Seen in the game, 2026-12-08 (player in a parked car, destination 1.3 km off, set on the game's map):
-- * No route exists on foot: the pin shows, slot 0 stays pending and no line is drawn. In a vehicle
--   slot 0 holds the destination's route (1525.7 m, 163 points); slots 1 and 2 were empty.
-- * Defaults: setting 0 = 0, setting 1 = 3. Setting 0 at 0..5 and setting 1 at 0 and 2..5 gave the
--   same route to the metre, with the waypoint taken off and put back after each change. Setting 1 = 1
--   left no route at all. Neither setting chooses between legal and shortest.
-- * After setting 1 = 1 the waypoint was found 2 km from where it had been (the user was in the game
--   too, so who moved it is not known): 2..5 were compared at that second place.
-- * GET_GPS_BLIP_ROUTE_FOUND/LENGTH stayed false/0 throughout: not the waypoint's route.
-- * Pins 12 m apart on one street gave routes of 1321.6 m and 2637.7 m ("around"): the route goes
--   to the node nearest the pin, whichever carriageway that is. This is what plugin.cpp fixes.
-- * PATH::_SIMULATED_ROUTE_CREATE loads, but SIMULATED_ROUTE_GET_ETA was 0 for every pin ("simulate").
-- * "tour" under each x3gps.ini setting, twelve pins: ignore_one_way alone changed one route
--   (2637.7 -> 1654.8), shortest_distance alone five, both together all twelve. README.md has the rest.
local ACTION = "info"
local SETTING = 0 -- setting id for "set" and "reset": 0 or 1
local VALUE = 0 -- value for "set"
local WX, WY, WZ = 0.0, 0.0, 0.0 -- position for "waypoint"
local SETTLE_MS = 3000 -- time given to the game to work a route out again

if not vise.native.available() then
    vise.log("gps: natives unavailable")
    return
end

local call = vise.native.call
local SLOTS = { 0, 1, 2 }

local function get(target: string, sig: string, ...): any
    local r = table.pack(pcall(call, target, sig, ...))
    if not r[1] then
        return "FAILED " .. tostring(r[2])
    end
    return r.n > 2 and table.concat({ table.unpack(r, 2, r.n) }, ", ") or r[2]
end

local function snapshot(label: string)
    vise.log(string.format("gps: [%s] settings 0=%s 1=%s, waypoint active=%s at (%s), blip route found=%s length=%s",
        label,
        tostring(get("PATH::_GET_VALUE_OF_GPS_SETTING", "i32->i32", 0)),
        tostring(get("PATH::_GET_VALUE_OF_GPS_SETTING", "i32->i32", 1)),
        tostring(get("MAP::IS_WAYPOINT_ACTIVE", "->b")),
        tostring(get("MAP::_GET_WAYPOINT_COORDS", "->v3")),
        tostring(get("PATH::GET_GPS_BLIP_ROUTE_FOUND", "->b")),
        tostring(get("PATH::GET_GPS_BLIP_ROUTE_LENGTH", "->i32"))))
    for _, slot in SLOTS do
        vise.log(string.format("gps: [%s] slot %d: has=%s pending=%s render=%s length=%s points=%s",
            label, slot,
            tostring(get("PATH::_HAS_ROUTE_IN_GPS_SLOT", "i32->b", slot)),
            tostring(get("PATH::_IS_PENDING_ROUTE_IN_GPS_SLOT", "i32->b", slot)),
            tostring(get("PATH::_GET_RENDER_ROUTE_IN_GPS_SLOT", "i32->b", slot)),
            tostring(get("PATH::_GET_ROUTE_LENGTH_IN_GPS_SLOT", "i32->f32", slot)),
            tostring(get("PATH::_GET_POINTS_COUNT_OF_ROUTE_IN_GPS_SLOT", "i32->i32", slot))))
    end
end

local function set(id: number, value: number)
    vise.log(string.format("gps: setting %d = %d -> %s", id, value,
        tostring(get("PATH::_SET_VALUE_OF_GPS_SETTING", "i32,i32->", id, value))))
end

local function reset(id: number)
    vise.log(string.format("gps: reset setting %d -> %s", id, tostring(get("PATH::_RESET_RADAR_GPS_SETTING", "i32->", id))))
end

-- Takes the waypoint off and puts it back where it was, so the game works the route out afresh:
-- a setting changed under a standing route changed nothing (2026-12-08), which proves little alone.
local function replace_waypoint()
    local ok, x, y, z = pcall(call, "MAP::_GET_WAYPOINT_COORDS", "->v3")
    if not ok then
        vise.log("gps: no waypoint coords: " .. tostring(x))
        return
    end
    get("MAP::CLEAR_GPS_PLAYER_WAYPOINT", "->")
    vise.wait(500)
    get("HUD::_SET_NEW_WAYPOINT_AT_COORD", "f32,f32,f32,i32->", x, y, z, 0)
end

local actions = {
    -- Does taking the waypoint off and on give the same route? The control for "sweep".
    replace = function()
        snapshot("before replace")
        replace_waypoint()
        vise.wait(SETTLE_MS)
        snapshot("after replace")
    end,
    -- Set a waypoint in the game that shows the detour, then run this: it is the baseline.
    info = function()
        snapshot("info")
    end,
    set = function()
        set(SETTING, VALUE)
        vise.wait(SETTLE_MS)
        snapshot("after set")
    end,
    reset = function()
        reset(SETTING)
        vise.wait(SETTLE_MS)
        snapshot("after reset")
    end,
    -- The same waypoint every run, so two runs can be compared. Three f32 cells, not a v3 (VISE's
    -- cookbook); the last argument's meaning is not known, 0 is what the cookbook passes.
    waypoint = function()
        vise.log("gps: waypoint -> " .. tostring(get("HUD::_SET_NEW_WAYPOINT_AT_COORD", "f32,f32,f32,i32->", WX, WY, WZ, 0)))
        vise.wait(SETTLE_MS)
        snapshot("after waypoint")
    end,
    -- The one that answers the question: with a waypoint set, tries each value of each setting and
    -- logs the route's length under it, then puts both settings back. A shorter length under some
    -- value is the "shortest route" switch.
    sweep = function()
        snapshot("baseline")
        for id = 0, 1 do
            for value = 0, 5 do
                set(id, value)
                replace_waypoint()
                vise.wait(SETTLE_MS)
                snapshot(string.format("setting %d = %d", id, value))
            end
            reset(id)
        end
        vise.wait(SETTLE_MS)
        snapshot("after sweep")
    end,
}

-- "bits" and "routes" below worked with a research build of plugin.cpp that is no longer kept: its
-- hook on the route start flipped bit n of the next request when this script read GPS setting
-- 0x58330000 + n + 1 (an id the game ignores; 0x58330000 stopped it, 0x5833FFFF wrote the route's
-- points to x3gps.log). With today's plugin they change nothing; their findings are in README.md.
local function flip(bit: number?)
    get("PATH::_GET_VALUE_OF_GPS_SETTING", "i32->i32", 0x58330000 + (bit and bit + 1 or 0))
end

-- The route of slot 0 once the game has worked it out, as "length/points" ("none" after 4 s).
local function route(): string
    for _ = 1, 16 do
        vise.wait(250)
        local okh, has = pcall(call, "PATH::_HAS_ROUTE_IN_GPS_SLOT", "i32->b", 0)
        local okp, pending = pcall(call, "PATH::_IS_PENDING_ROUTE_IN_GPS_SLOT", "i32->b", 0)
        if okh and okp and has and not pending then
            return string.format("%.1f/%s", get("PATH::_GET_ROUTE_LENGTH_IN_GPS_SLOT", "i32->f32", 0),
                tostring(get("PATH::_GET_POINTS_COUNT_OF_ROUTE_IN_GPS_SLOT", "i32->i32", 0)))
        end
    end
    return "none"
end

-- Flips each bit of the request from FIRST to LAST in turn and logs every one that changes the route.
-- The bit is logged before it is tried, so a crash names it: set FIRST past it and run again.
local FIRST, LAST = 8, 0x48 * 8 - 1
local SKIP = { [0x04] = true, [0x08] = true, [0x0c] = true, [0x10] = true } -- floats and a hash, by dword
actions.bits = function()
    flip(nil)
    replace_waypoint()
    local baseline = route()
    vise.log("gps: bits baseline " .. baseline)
    for bit = FIRST, LAST do
        if not SKIP[bit // 32 * 4] then
            vise.log("gps: bit " .. bit)
            flip(bit)
            replace_waypoint()
            local r = route()
            if r ~= baseline then
                vise.log(string.format("gps: bit %d (byte 0x%02x bit %d) -> %s", bit, bit // 8, bit % 8, r))
            end
        end
    end
    flip(nil)
    replace_waypoint()
    vise.log("gps: bits end, route " .. route())
end

-- No "car" action: VEHICLE::GET_CLOSEST_VEHICLE(pos, 80.0, model 0, flags 70) faulted reading 0x8 and
-- the game closed (2026-12-08). For tests the player is seated by x3Vice's feature test instead:
-- X3VICE_FEATURE_TEST=1 X3VICE_FEATURE_TEST_ONLY=9003 spawns a vehicle with the player inside.

-- Seen 2026-12-08 from a parked car, destination 1076 m away in a straight line, baseline 1321.6 m:
-- only six bits of the request change the route. 297 none; 332 -> 853.8; 364 and 394 -> 1292.2;
-- 433 -> 1350.5; 482 -> 2637.7. "routes" writes each of those routes' points to the plugin's x3gps.log.
local TRY = { 332, 364, 394, 433, 482 }
actions.routes = function()
    for i = 0, #TRY do
        flip(TRY[i])
        replace_waypoint()
        vise.log(string.format("gps: route with bit %s: %s", tostring(TRY[i]), route()))
        get("PATH::_GET_VALUE_OF_GPS_SETTING", "i32->i32", 0x5833FFFF)
    end
    flip(nil)
    replace_waypoint()
end

-- Does the route depend on which side of the road the pin is on? Puts the pin on a grid round
-- (WX, WY, WZ), STEP metres apart, and logs each route; the plugin writes its points to x3gps.log.
local STEP, RINGS = 12.0, 2
actions.around = function()
    flip(nil)
    for dy = -RINGS, RINGS do
        for dx = -RINGS, RINGS do
            get("MAP::CLEAR_GPS_PLAYER_WAYPOINT", "->")
            vise.wait(300)
            get("HUD::_SET_NEW_WAYPOINT_AT_COORD", "f32,f32,f32,i32->", WX + dx * STEP, WY + dy * STEP, WZ, 0)
            vise.log(string.format("gps: pin %+d %+d (%.0f, %.0f): %s", dx, dy, WX + dx * STEP, WY + dy * STEP, route()))
            get("PATH::_GET_VALUE_OF_GPS_SETTING", "i32->i32", 0x5833FFFF)
        end
    end
end

-- The same grid through the game's "simulated route" natives, which take both ends as positions and
-- need no GPS slot: do they see the same difference between pins a few metres apart?
actions.simulate = function()
    local _, ped = pcall(call, "PLAYER::PLAYER_PED_ID", "->h")
    local _, px, py, pz = pcall(call, "ENTITY::GET_ENTITY_COORDS", "h,b->v3", ped, true)
    for dy = -RINGS, RINGS do
        for dx = -RINGS, RINGS do
            local ok, id = pcall(call, "PATH::_SIMULATED_ROUTE_CREATE", "v3,v3->i32", px, py, pz, WX + dx * STEP, WY + dy * STEP, WZ)
            local loaded = false
            for _ = 1, 16 do
                vise.wait(250)
                loaded = ok and get("PATH::SIMULATED_ROUTE_IS_LOADED", "i32->b", id) == true
                if loaded then break end
            end
            vise.log(string.format("gps: sim %+d %+d id=%s loaded=%s eta=%s", dx, dy, tostring(id), tostring(loaded),
                tostring(get("PATH::SIMULATED_ROUTE_GET_ETA", "i32->f32", id))))
            if ok then get("PATH::_SIMULATED_ROUTE_DELETE", "i32->", id) end
        end
    end
end

-- The route to each of a spread of pins, to compare x3gps.ini settings: run it once per setting.
local TOUR = {
    { -1298.0, -1120.0, 4.7 }, { -1456.8, -1146.6, 2.6 }, { -2673.9, 791.2, 3.7 }, { -800.0, -700.0, 5.0 },
    { -600.0, -1500.0, 5.0 }, { -1800.0, -300.0, 5.0 }, { -1000.0, 200.0, 5.0 }, { -2000.0, -1200.0, 5.0 },
    { -1286.0, -1120.0, 4.7 }, { -400.0, -900.0, 5.0 }, { -1500.0, -700.0, 5.0 }, { -900.0, -1300.0, 5.0 },
}
actions.tour = function()
    local seen = {}
    for i, pin in TOUR do
        get("MAP::CLEAR_GPS_PLAYER_WAYPOINT", "->")
        vise.wait(300)
        get("HUD::_SET_NEW_WAYPOINT_AT_COORD", "f32,f32,f32,i32->", pin[1], pin[2], pin[3], 0)
        vise.wait(SETTLE_MS) -- long enough for the plugin's own trials when best_side is on
        seen[i] = route()
    end
    vise.log("gps: tour " .. table.concat(seen, " "))
end

-- Whether the game counts the player as in a vehicle: no route is planned otherwise.
actions.state = function()
    local _, ped = pcall(call, "PLAYER::PLAYER_PED_ID", "->h")
    vise.log("gps: in vehicle = " .. tostring(get("PED::IS_PED_IN_ANY_VEHICLE", "h,b,b,b->b", ped, false, false, false)))
end

local done = false
vise.on_tick(function()
    if done then return end
    local ok, ped = pcall(call, "PLAYER::PLAYER_PED_ID", "->h")
    if not ok or not vise.native.handle_valid(ped) then return end -- the save is still loading
    done = true
    local run = actions[ACTION]
    if not run then
        vise.log("gps: unknown action " .. ACTION)
        return
    end
    vise.log(string.format("gps: action %s, player at (%s)", ACTION, tostring(get("ENTITY::GET_ENTITY_COORDS", "h,b->v3", ped, true))))
    run()
    vise.log("gps: action " .. ACTION .. " done")
end)

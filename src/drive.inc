// Auto drive from the normal camera. The game drives the car along the route by itself, but only in its
// cinematic camera; a native of its own lifts that. How, and what ends it, is from GPS-Tools by Broekmans
// (MIT, see vendor/gps-tools). Not a header: x3gps.cpp includes this inside its namespace, after stops.inc.
//
// What is switched on here is switched off again: at the end of the route, when the player takes over, when
// a mission begins, and when the player leaves the car.

constexpr std::uint32_t n_auto_camera = 0x04507C30,  // PLAYER::_SET_PLAYER_BEHAVIOUR_OVERRIDE_CAMERA ()
                        n_auto_clear = 0x044FD5B0,   // PLAYER::_CLEAR_PLAYER_BEHAVIOUR_OVERRIDE_CAMERA ()
                        n_auto_disabled = 0x04507BD0, // PLAYER::_SET_PLAYER_AUTOPILOT_DISABLED (disabled, stop now)
                        n_auto_drives = 0x04503260,  // PLAYER::_IS_PLAYER_IN_VEHICLE_USING_AUTO_DRIVE ()
                        n_pressed = 0x04BCF600,      // PAD::IS_CONTROL_PRESSED (0, control)
                        n_cutscene = 0x04BF56C0;     // CUTSCENE::IS_CUTSCENE_PLAYING ()
constexpr std::uint32_t kBrakes[] = {joaat("input_veh_brake"), joaat("input_veh_car_brake")}; // a tap is the game's own "slower"
constexpr std::uint32_t kHands[] = {joaat("input_veh_handbrake"), joaat("input_veh_car_handbrake"), joaat("input_veh_exit"),
                                    joaat("input_veh_move_left_only"), joaat("input_veh_move_right_only")};
constexpr std::uint64_t kDriveStartMs = 6000, kDriveLostMs = 4000, kDriveHandsMs = 1000, kDriveBrakeMs = 700, kDriveRouteMs = 1500;

std::atomic<bool> g_auto{false};     // x3GPS has auto drive on
std::atomic<int> g_auto_said{0};     // how the last one ended, for the menu: kAutoSaid
bool g_auto_dead = false, g_auto_began = false;
std::uint64_t g_auto_at = 0, g_auto_idle = 0, g_auto_brake = 0, g_auto_route = 0;

// Its own guard: a native here that faults ends auto drive, not the routing.
bool auto_native(std::uint32_t native, Call& c)
{
    Frame frame{c.args, c.returns, c.count, 0};
    if (g_auto_dead)
        return false;
    if (guarded(g_base + native, &frame))
        return true;
    g_auto_dead = true;
    g_auto = false;
    log("auto drive: the native at %x faulted: none until the game restarts", native);
    return false;
}
bool auto_flag(std::uint32_t native)
{
    Call c;
    return auto_native(native, c) && (c.returns[0] & 0xFF);
}
template <std::size_t N> bool any_down(const std::uint32_t (&controls)[N])
{
    return std::any_of(std::begin(controls), std::end(controls), [](std::uint32_t control) {
        Call c;
        c.push_i32(0);
        c.push_u32(control);
        return auto_native(n_pressed, c) && (c.returns[0] & 0xFF);
    });
}

void drive_stop(int said, const char* why)
{
    if (!g_auto.exchange(false))
        return;
    Call camera, off;
    auto_native(n_auto_clear, camera);
    off.push_u64(0); // not forbidden from now on,
    off.push_u64(1); // but stop now
    auto_native(n_auto_disabled, off);
    g_auto_said = said;
    log("auto drive: off, %s", why);
}

void drive_switch()
{
    if (g_auto) {
        drive_stop(kAutoOff, "switched off");
        return;
    }
    if (g_auto_dead || g_wheel != Wheel::Player || !waypoint_active()) {
        g_auto_said = g_wheel != Wheel::Player ? kAutoNoCar : kAutoNoRoute;
        log("auto drive: needs the player at the wheel and a waypoint");
        return;
    }
    Call camera;
    if (!auto_native(n_auto_camera, camera))
        return;
    g_auto_at = g_auto_idle = g_auto_route = GetTickCount64();
    g_auto_brake = 0;
    g_auto_began = false;
    g_auto = true;
    g_auto_said = kAutoOff;
    log("auto drive: on, waiting for the game to take the wheel");
}

void drive_tick()
{
    static std::uint64_t last = 0;
    const std::uint64_t now = GetTickCount64(), gone = now - last;
    last = now;
    if (Do wanted = Do::Drive; g_do.compare_exchange_strong(wanted, Do::Nothing))
        drive_switch();
    if (!g_auto)
        return;
    if (gone > 250) { // paused, or the map was open: that time does not count
        g_auto_at += gone, g_auto_idle += gone, g_auto_route += gone;
        g_auto_brake = 0;
    }
    if (g_wheel == Wheel::Other)
        return drive_stop(kAutoOff, "the player left the wheel");
    if (*title(kMissionRva) || auto_flag(n_cutscene))
        return drive_stop(kAutoOff, "a mission or a cutscene");
    if (waypoint_active())
        g_auto_route = now;
    else if (now - g_auto_route > kDriveRouteMs)
        return drive_stop(kAutoOff, "the route is done");
    if (now - g_auto_at > kDriveHandsMs) {
        if (!any_down(kBrakes))
            g_auto_brake = 0;
        else if (!g_auto_brake)
            g_auto_brake = now;
        if ((g_auto_brake && now - g_auto_brake > kDriveBrakeMs) || any_down(kHands))
            return drive_stop(kAutoOff, "the player took over");
    }
    if (auto_flag(n_auto_drives)) {
        g_auto_idle = now;
        if (!g_auto_began)
            log("auto drive: the game drives");
        g_auto_began = true;
    } else if (now - g_auto_idle > (g_auto_began ? kDriveLostMs : kDriveStartMs)) {
        drive_stop(g_auto_began ? kAutoOff : kAutoNotHere, g_auto_began ? "the game stopped driving" : "the game does not drive this vehicle, or not here");
    }
}

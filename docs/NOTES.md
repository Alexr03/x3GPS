# Notes

## VISE port (0.3.0)

- x3GPS is now a VISE plugin (`x3GPS.asi`, VISE's plugins folder). It no longer ships as a DLL for
  larp's mods folder; v0.2.0 is the last of those.
- VISE gives the tick (`register_tick`) and the one hook we keep (`register_hook` on the route
  start, with the first 8 bytes checked). The old tick hooks on GET_GAME_TIMER, GET_FRAME_TIME and
  _CAN_PED_ENTER_MOBILE_PHONE_STATE are gone, as is the home-made detour code.
- Natives are still called by handler address, as before, now from VISE's tick thread. Not yet
  moved to `invoke_native`; that would need hashes for each one.
- Compile-checked only with clang for Windows (x3gps.cpp); not yet run in the game.
- The Home-key panel is gone. Settings are a page in vise-menu (`menu.cpp`, via vise-menu's extension
  table, copied in part from VISE's `sdk/examples/custom_menu_plugin.cpp`). Rows write `x3gps.ini`;
  the plugin re-reads it twice a second. The preset row is back (it sets the three switches and shows Custom when they match none). If `vise-menu.asi` is
  absent the plugin still routes; edit `x3gps.ini` by hand.

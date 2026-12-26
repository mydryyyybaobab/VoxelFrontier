# Full feature-parity audit, first source pass

Baseline: pinned web/Go source at 4b9e93f618f8a72ed9ca76eae09e680a4ab47eae,
read from locally recovered web-reference. Native target is recovered
native-c plus changes already present during this review. No launch, live
service access or real saves were involved. Ongoing settings/world picker/
doors work is tracked separately. This is a release gate, not a count of
implemented features or a claim that every clickable control was exercised.

## Must close or explicitly agree to a platform exception

| Severity | Observable difference | Evidence and proposed check |
|---|---|---|
| P0 | Native solo has no chat/console entry; online chat cannot provide administrative input or show command result as distinct feedback. Web supports /seed, /help, /locate, /time, /tp, /give, /setblock, /summon, /clear, and the Depths command path. | web-reference/web/index.html #chatPanel, #adminToken; app.js message submit (around 1039); console.go; check main.go access policy before exposing any command. Native client.c chat_key only sends through vn_chat, chat entry only zone 4, net.c message body currently text/token. Fixture: valid and malformed commands; local solo behavior and co-op verified authorization/refusal, no client-side privilege elevation, no credentials persisted/logged. Read /seed and Depths help as their own regression. |
| P0 | Expedition journal allows only return to the last saved location; Native online route_return_id points at one mark. Browser lists and selects any previous discovery, shows active mark, coordinates, compass-required feedback, and has a Depths objective section. | Browser app.js renderSurveyLog/surveyReturn, survey.js API semantics as referenced from game.go; compare native compass.inc route_return, client.c journal and net.c snapshot survey handling. Test record three kinds in both modes, pick older entry, change/cancel route, save/rejoin, select without compass, and confirm no mixed-player state. |
| P0 | Connecting to friend rooms does not mirror relay status, retry and invitation/QR flows; joining Native commonly fixes origin and presenting only a code/pasted public URL is insufficient for host-local room handoff. Native retains same profile internal retry, which is not an equivalent connection UI. | Web index.html #relayState/#relayPauseState/#coopCodeError/#coopPaste/#coopInvite/#coopPauseInvite; app.js calls /api/relay and /api/coop. Native client.c zone 2–4 and field-board.inc show roster/PvP and vn_ready; net.c origin rules. Test local private room while host unavailable, starting/restarting, entering correct/invalid codes, same token profile, room/share credentials never mistaken for host key, clipboard only explicit. Respect permission rules, never relax production TLS policy to make test work. |
| P1 | Combat feedback and visibility: web separates received/outgoing damage values and critical strike, and draws telegraphed slash/slam/projectile aim cues. Native has internal encounter/projectile simulation and camera shake but does not carry the full cue/hit/strike fields through the client, so important dodge information can be hidden. | Browser app.js ingest/HUD hitSeq/strikeSeq, render.js buildActor/attackCue/attackTarget. Native net.c actor snapshot parses groups but not those fields; client.c target and shake, depths.inc cues internal. Synthetic timed boss invite/solo and PvP: observe cue before damage, distinguish crit/noncrit, prove hits don't duplicate across snapshot replay, account for AFK/Grace. |
| P1 | Scene state lacks some browser-world feedback despite all three Native views: open chest lid, kiln heat light, mining break debris, and qualitative differences in water/translucency, hand/swing/daylight/fog, animals and model animation. Logic/visual asset existence alone does not establish matching presentation. | Browser app.js applyChange calls shed; render.js openChests, heatSources, attack cues, fog, quality. Native net.c does not expose openChests/heatSources and Native rendering does not consume them. Compare matched seed/time/pose with source scene and depth occlusion, test native and web actors with identical snapshots including chest and kiln transitions. Separate image fixtures from real interactive view tests. |
| P1 | Desktop drag-and-drop inventory workflows are missing even though click selection and amount modes exist; check exact online/offline split, swaps, full stack behavior, workbench selection/preview, kiln result display, and touch equivalents. Browser shows item affordance, separate bag/quickbar capacity and vitals/deaths on inventory screen. | Browser app.js renderBag/renderChest/renderKiln/renderTrades/previewRecipe. Native client.c craft_click/book_click/chest_click and SDL handlers, survival.inc move_stack. Recipe book/filter already exists; do not call it absent. Native extra manual crafting grid/double chest are not substitutes for browser workflows; preserve compat for earlier saves. Test 1/half/all across hotbar, bag, chest and kiln, occupied/full target, wait for co-op result, NACK unchanged, desktop physical drag and actual touch. Verify progress denominator from actual recipe, not hardcoded 8 seconds (client.c kiln_draw). |
| P1 | HUD feedback omits the full contextual prompt precedence, including compass bearing/distance, nearby trade or station interaction names, wet/deep fishing/timing, and bandage cooldown. Missing transient chat preview/history capacity differs (six parsed slots vs web 100 history; browser chat input accepts 256 characters, native buffer measured in bytes). | Browser index.html #interactHint/#chatPreview and app.js renderHud/submit; native client.c draw/chat_panel and vf_bridge.h VF_CHAT and VF_CHAT_TEXT. Test Russian UTF-8 limits, stable prompts while eye or iso aimed, dismiss modal and handle focus-loss, outgoing local vs co-op chat safety. |
| P1 | Physical mobile and video interoperability remain unproven. Browser controls expose pause, chat, inventory, look/selection, hit, use, jump, crouch, sprint. Native renders hit targets in fixed logical coordinates; portrait letterbox/cutouts, app-switch input clearing, multi-touch mining while moving, IME/code paste and journal/actions need real tests. | Browser index.html #touchControls, app.js pointer handlers; native client.c SDL_FINGER* logic, settings screen and Android manifest/activity. Run Android ARM64 tests at narrow and wide aspect ratios, portrait/landscape, app background while held input, resize, simultaneous gestures and losing focus. Linux or screenshot is not a physical phone check. |

## Broader behavior and release checklist

- Desktop keyboard parity, selected slot change while fishing/mining,
  attack release on overlays/focus loss/reconnect, character name and phase
  retention. No live service change is required to stage this check.
- Survival and world parity verify with production paths (not development
  trigger or only direct C calls): same-seed world and preserved old worlds,
  structure loot/biome villages, villager panic and role trades, auto-jump/
  swimming/door collision, supported interaction, ore/harvest/wear timings,
  health/hunger/drowning/heat/death/AFK, mining loot/item pickup, farm growth
  and furnace clock, all Depths progression including save/restart and
  return. Python/Go fixtures can compare mechanics; on-device play separately.
- Achievements tutorial flags (wood, bench, pick, fire, iron), shelter, air,
  weather and field orders already have some Native implementation; verify
  flag gets set at the correct source event, persists and UI moves to the next
  task. Exercise all order kinds, cancel, one-time rewards, day rollover,
  authoritative time and replay after same-profile recovery.
- One native+one browser through the same isolated test relay with ~1.5 s
  RTT, move/slabs/door/water, mine both directions and release during a
  simulated break, reconnect same profile, separately restart relay and
  verify Go host re-enrollment, denied PvP/hurt while AFK, stationary user
  count and progress. Pass/skip each scenario; don't equate less rubberbanding
  with lower network latency.
- Same revision and source hashes across Linux/Windows/Android artifacts;
  launch on actual target where available, exact signed build verification,
  dynamic dependency notices, protected file failure fixtures, imported Go
  snapshots solely via copies, no packaging working saves or credentials.

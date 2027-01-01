# Transform Changelog

## 1.55.1 — ENV caption build fix (2027-01-01)

- Complete the Template v0.1.91 ENV label port by adding the missing fixedCaptionWidth member and its matching native-width caption rendering branch. Resolve MSVC C2039 without changing DSP, parameter IDs, panel geometry or any other control behaviour.
- Increment the build version. Windows rebuild remains to be verified.

## 1.55.0 — Template v0.1.91 sequencer, envelope follower and hard steps (2027-01-01)

- Integrate the exact Template v0.1.91 sequencer/Gate and ENV panel, direction clock, detector, target evaluator, circular range-link artwork, selector response, centre-detent interaction and bounded LED halos. Keep the existing GUI dimensions and product controls.
- Introduce Normal, Env Played, Env Step, Played and Step as alphabetically presented Direction Modes for each sequencer. Reserve the old Played direction index for automation compatibility and migrate old saved Played settings to Forward + Played. MIDI chord phrases advance only once. ENV motion uses the previous callback's edge summary.
- Add the independent INT/EXT envelope follower with sensitivity, attack, release, HP, LP, bipolar depth, live graph and sixteen destination slots. Reuse the existing external sidechain input; do not affect dedicated effect sidechain behaviour or the twelve auxiliary sends. Remember the expanded panel, selected bank and ENV view per host instance. Append the two Envelope theme colours.
- Preserve all 259 original target IDs; append Bypass, twelve FX power destinations and eight ENV controls. Use the shared mirrored selector response in all three polarities, including shaped Depth/Offset. Interpret Bypass as Power for modulation only and keep its stored parameter unchanged. Drag FX power LEDs without disturbing effect reordering. Animate affected power states and sends without changing manual state.
- At zero SQ attack/release or in Step modes, bypass generic downstream parameter ramps for owned, nonzero-depth targets, including main MIX/OUT/Power and send levels. Retain ordinary automation smoothing, nonzero sequencer envelopes and intrinsic effect/transport transitions. Expand GT ATT and GT REL to 0–100 ms; zero bypasses both Gate smoothing stages for that edge.
- Complete partial or older presets with immutable factory defaults, including blank/missing values; save completed state. Preserve verified schema migrations and discard unverified legacy target indices rather than guessing. Advance schema 26 to 27 without reordering existing target IDs. Preserve pins, theme, text, user wavetable, routing and per-instance MIDI maps.
- Standalone tests: 786,796 Gate/hard-step regression cases, 15,120 Power/polarity cases, shaped thresholds, MIDI phrase/Step clocks, detector behaviour, preset completion, send hard steps and normal ramps. Source parity verified for the shared algorithms and panel. Windows JUCE compilation, GUI zoom and host audio/automation tests still required. README and Resources unchanged.

## 1.54.2 — Build warning fix (2026-12-27)

- Resolve MSVC C4458 in updateSendAppearance() by renaming the local properties reference to sliderProperties. No functional, DSP, parameter or GUI layout changes.
- Restore the Transform parent folder in the update archive. Only changed files are supplied; README and Resources remain untouched.

## 1.54.1 — Pinned FX sends and inactive-send dimming (2026-12-27)

- Adapt Vortex v1.32.2's exact ordered five-slot pinning logic to Transform's twelve independent send levels. Each SENDS knob has an 8 px pin LED on its left. Click to append its live, linked rotary to the toolbar; click again to remove it and compact the remaining slots. A sixth pin is refused without displacing existing pins. Keep the original FX on/off states, send levels, logo, routing icon, preset controls and GUI dimensions intact.
- Store the ordered pin layout in both named sound presets and individual host/project states; older/INIT states without it restore no pins. Retain stable FX IDs across reorders, existing automation, MIDI Learn, sequencer targets and schema 26. Toolbar and panel copies share the same parameter. Keep separate MIDI Learn hit regions for duplicate controls; randomising an FX does not randomise pinned sends.
- Add the independent Send Pin LED theme role, factory #61D883 from Vortex. The shared theme engine persists it with all other colours and restores factory green for older themes missing the role.
- Dim both representations of inactive FX sends using Vortex's exact editable bypass opacity (58%); suppress inactive sequencer animation without changing their manual values or pins. Re-enable restores full brightness automatically.
- Standalone tests checked all 1,048,576 packed pin states, including 108,385 valid ordered layouts and their toggles against Vortex, and named/global theme colour persistence and legacy fallback using the existing theme test harness. Representative native-font glyph bounds fit all five-pin permutations without overlap. Audio processing source and parameter definitions are unchanged. Windows JUCE build and host GUI testing remain outstanding. README and Resources unchanged.

## 1.54.0 — Independent FX output sends (2026-12-27)

- Add twelve independent named auxiliary stereo output buses alongside the existing main stereo output, disabled by default until activated in the host. The new routing icon immediately left of the preset selector opens a two-row SENDS panel; clicking it again or choosing an FX restores the effect panel. Knob order follows the FX selector order, while host bus identities remain fixed.
- Each 0–100% send is silent by default and independent of the main MIX and OUT. Tap the cumulative signal after the named effect; the linked stage offers corrected-only TUNE, pre-harmony PITCH and isolated added HARMONY voices. Disabled effects and master bypass silence their sends; Gate EFFECT and OUTPUT modes also apply. Compensate remaining fixed chain latency, ramp levels over 20 ms and invalidate tap histories during FX reordering. No changes to the normal serial DSP path or other control layouts.
- Append twelve automatable send parameters and sequencer targets 248–259; MIDI Learn uses the existing instance-local mechanism. Schema 26 restores schema 25 and earlier supported presets/projects with zero send levels and retains all previous target IDs.
- Standalone C++17 tests passed for send level smoothing, disabled outputs, latency alignment through four FX orders, separate linked-stage signals, unchanged main signal when sends are active, and identical sampled GRAIN regression renders versus 1.53.2. Windows JUCE build, host output activation/routing and GUI verification remain outstanding. README and Resources unchanged.

## 1.53.2 — SPEAK sibilance control (2026-12-27)

- Add SIB (Sibilance, 0–100%, default 0%) to the SPEAK generator. Apply phoneme-aware noise attenuation before the resonators and direct hiss output: strongest on S/Z (up to 30 dB of source-noise attenuation), gentler on SH/ZH and CH/JH. Retain voiced excitation, vowel tone, speech timing and pitch; smooth consonant gain changes over a short, sample-rate-independent time. The separate DE-ESS effect is untouched.
- Place SIB beside HI CUT and LEVEL at the right end of the upper row. Use six equal 80 px columns in the existing panel, retaining the native 11 px header font, 72 px readouts and unchanged rotary height. The new control supports MIDI Learn, automation and sequencer targeting.
- Append the new host parameter without reordering existing parameters, append target choice 247, and accept schema 24 under schema 25. Older presets retain the original sound with SIB at 0%.
- Standalone C++17 tests passed: isolated S reduction measured approximately 13 dB at 50% and 27.5 dB at 100%; SH/CH are progressively reduced, Z retains voicing, and unrelated isolated phonemes are unchanged. Factory speech render is bit-identical to 1.53.1. Tests also passed for target IDs, phrase timing, serial-chain output, random simultaneous parameter sweeps and MIDI retriggers at six sample rates. Windows/JUCE build, actual GUI and listening tests remain outstanding. README and Resources unchanged.

## 1.53.1 — SPEAK vocal character and expression (2026-12-27)

- Remove the redundant local speech MIX. LEVEL now controls the generated voice output, with the existing global MIX available to blend the full FX chain with the input. The enabled SPEAK stage retains its previous fully-wet generator behaviour and bypass crossfade.
- Strengthen MOUTH with a wider formant-frequency range and more pronounced open/closed resonance balance. Increase maximum EXPR pitch inflection to three times its previous strength, with stronger syllable emphasis and singing vibrato. Preserve the original 45% EXPR default.
- Add ROBOT (0–100%, default 50%): softer, less mechanical articulation at the low end; more regular pitch, band-limited pulse excitation and sharper articulation at the upper end. Add bipolar VOICE (-100–100%, default 0%): deeper masculine to brighter feminine voice character. VOICE changes the speech pitch and vocal tract resonances, but retains the selected MIDI note in Sing mode. Both controls fit the existing five-by-two rotary grid and support automation, MIDI Learn and sequencer targeting.
- Schema 24 clears the obsolete schema-23 Speech Mix target instead of redirecting it to Robot. Retain Speak Trigger choice 245 and append Voice Character choice 246; remove the old MIX parameter ID. All unrelated parameters, targets, effects, routing and layouts are unchanged.
- Standalone C++17 tests passed for speech, phonetic and MIDI renders, level and bypass behavior, all four revised controls, six sample rates, simultaneous control sweeps, target migration and serial-chain rendering. The factory speech render is bit-identical to 1.53.0; the new Voice control preserves Sing pitch. Windows/JUCE build and real-host listening tests remain outstanding. README and Resources unchanged.

## 1.53.0 — SPEAK text-to-voice generator (2026-12-27)

- Add an independent, offline English text/phonetic voice generator using an original rule-based pronunciation and formant-synthesis engine. The new SPEAK page provides a multiline 512-character editor, Text/Phonetic and Speech/Sing radio selections, a trigger button, and Pitch, Speed, Mouth, Throat, Expression, Breath, High Cut, Level and bipolar Mix controls. Enter triggers speech; Shift+Enter inserts a new line.
- Retrigger from the button, MIDI note-on (C4 reference, velocity, ±2 semitone pitch bend), or a rising sequencer action. Speech is monophonic/one-shot and independent of audio input; the Sing mode follows musical pitch. Text persists with presets and host state. Use the existing centre detents, MIDI Learn, automation, sequencer targeting, tooltips and theme colours.
- Fit twelve equal 63 px FX buttons in one row, retaining 5 px gaps, native font and 8 px power indicators. SPEAK is the first factory stage and independently reorderable; the existing Tune/Pitch/Harmony group remains linked. Preserve all prior stage-order ranks and latency. Route generated speech to the pitch detector when SPEAK precedes the linked stage.
- Append new host parameters and sequencer targets 236–245, including the nonpersistent Speak Trigger. Schema 23 restores schema 22 and earlier supported schemas by ID and retains existing relative FX ordering; older states receive the factory speech text and disabled SPEAK.
- Standalone C++17 tests passed for all 3,628,800 order ranks, legacy migration, speech and phonetic renders, control response, multiple sample rates, MIDI note/pitch bend and serial-chain output; sampled GRAIN renders with SPEAK disabled were bit-identical to 1.52.12. Pronunciation is rule-based and not an exact copy of another speech engine. Windows JUCE build, actual host GUI and listening verification remain outstanding. README and Resources unchanged.

## 1.52.12 — ANIMATE preference persistence (2026-12-27)

- Fix shutdown resetting the saved ANIMATE flag to zero after the sequencer panel was destroyed. Save before panel destruction as in Template and Afterglow. ANIMATE changes are written immediately to Settings.ini and restored to all three banks when an editor opens. Other GUI preference writes retain the last explicit ANIMATE selection, including when an older editor closes. No DSP, parameter, preset or layout changes.

## 1.52.11 — Consistent BUFFER button colours (2026-12-27)

- Use the same theme-aware gold active fill, border and text styling for CAPTURE as HOLD and LOOP, including sequencer animation. Preserve all button geometry, tooltips, trigger behavior and DSP.

## 1.52.10 — BUFFER capture and hold sequencer targets (2026-12-27)

- Lower the BUFFER action row by 5 px with matching 4 px left and bottom margins; reduce space above the buttons by 2 px, increasing the display height from 94 to 101 px. Use native-width :: CAPT and :: HOLD captions; preserve full tooltip names and all other panel geometry.
- Drag the new :: markers into any sequencer bank to assign Buffer Capture or Buffer Hold. CAPTURE triggers once per rising active excursion, respecting GRID; HOLD follows the sequenced binary state without writing to its stored manual value. Both use target ownership, depth, phase and bank polarity. Retain the existing manual buttons, M/T mode and highlight/animation behavior. Append choices 234–235 and accept schema 21 under schema 22 without remapping the previous 233 choices. No new persistent CAPTURE parameter or change to BUFFER/GRAIN processing.
- C++17 standalone target, polarity/depth, rising edge and representative-font layout checks passed; a synthetic buffer render verified two separate captures, no repeating capture on a sustained high step, and sequenced HOLD protection and release. Windows/JUCE compilation and real host interaction remain to be verified. README and Resources unchanged.

## 1.52.9 — Unified BUFFER panel (2026-12-27)

- Combine Transport and Rhythm into one 18-knob BUFFER panel, retaining two equal rows and existing knob dimensions. Move DIR and TRIGGER into a single right-hand column, and move CAPTURE, LOOP and HOLD below the slightly shorter live/captured display. LOOP and HOLD use standard buttons; HOLD uses Afterglow’s 8 px M/T indicator to switch existing momentary and toggle operation. Measure native-width captions and drag markers independently to keep captions centred and avoid truncation.
- All existing parameter IDs, ranges, defaults, targets, preset schema, processor and DSP remain unchanged; GRAIN is unchanged. Retain the old host page flag for compatibility, but ignore it when laying out BUFFER. Standalone C++17 bounds checks pass using representative native-font metrics (three fonts, both rows); button geometry checks pass. Windows/JUCE compilation and actual host layout still require verification. README and Resources unchanged.

## 1.52.8 — Consistent bipolar centre detents (2026-12-27)

- Share identical centre-detent and precision slider headers between Template and Transform. Automatically include every attached rotary spanning zero, including signed FX controls and sequencer DEPTH/OFFSET; explicitly retain the true neutral of unsigned-encoded MIX controls. Arc behaviour follows the actual neutral position.
- Normal drag gently catches within 1.5% of knob travel and on crossing zero; wheel and Shift+wheel/drag catch crossings without trapping departure from centre. Retain one-fifth fine sensitivity, native legal increments and host gestures. Typed edits and existing middle/double-click factory/preset restoration do not snap; MIDI Learn, automation, sequencer modulation, preset/state, DSP and geometry are unchanged.
- Standalone C++17 interaction tests using a stand-in JUCE slider pass for signed and encoded centres, asymmetric/skewed ranges, both wheel directions, single-increment departure, drag and Shift precision, typed edits and reset callbacks. Real JUCE/Windows build and PHI interaction still require verification. README and Resources unchanged.

## 1.52.7 — Repetitive BUFFER segment playback — 27 December 2026

- Replace the dedicated BUFFER overlapping micrograin scheduler with a crossfaded local segment loop. SIZE sets the duration of the repeating excerpt, DENSITY sets how often it retriggers/selects new material, and SPEED moves through the capture independently of pitch (0% keeps the playback position stationary). Quantise source anchors to segment-sized cells, so rapid retriggers repeat material rather than becoming ordinary playback at unity speed/pitch. Smaller sizes and faster retriggers can produce more extreme textures with the same controls.
- Automatically crossfade each segment seam, new anchors and changes in SIZE/PITCH, including a read-side crossfade of the live overdub splice. Retain all recording, OVERDUB, HOLD, CAPTURE, REFRESH, LOOP, direction, rhythm and MIX controls, default values, automation/target IDs and preset schema. No new mode, GUI geometry changes or added fixed latency. Existing BUFFER presets may sound different with the new engine; the separate live GRAIN remains bit-identical.
- Standalone renders verify exact 50/250 ms loop periods and 4/10 Hz retrigger periods, stationary SPEED 0%, preserved OVERDUB lock/resume and MIX dry/centre/wet endpoints, constant-input short-loop continuity and one-shot stopping at 16/48/192 kHz mono/stereo. Synthetic extreme pitched/overdub sweeps show smoother read-side splice transitions; no near-silent 10 ms windows in the tested continuous renders. Address/undefined-behaviour sanitizer checks also pass for capture, production chain independence and extreme multi-rate modulation (leak detection disabled). Real material still requires listening verification. Windows/PHI build and host testing remain outstanding. README and Resources unchanged.

## 1.52.6 — BUFFER MIX centre reset — 27 December 2026

- Set the BUFFER MIX factory default to its bipolar centre, 0% (equal dry/wet). The existing middle-click Init reset now returns to that value. Use the same 2-point centre detent as the main MIX knob, without adding any other snapping.
- Retain all v1.52.5 sound processing, grain and loop transitions, OVERDUB, REFRESH, other defaults and parameter IDs. Previously saved presets and DAW states retain their stored MIX values; the existing Default/INIT file is not overwritten. README and Resources unchanged.

## 1.52.5 — Remove unnecessary BUFFER playback mode — 27 December 2026

- Remove PLAYBACK MODE, SMOOTH/GRANULAR selectors, their attachments and the former final bufferPlaybackMode host parameter. BUFFER always uses the existing granular playback path; the former transparent time-stretch selection is no longer available. Retain SIZE/DENSITY enablement whenever BUFFER is on, existing HOLD and LOOP positions and every other control's geometry. Do not alter the separate GRAIN effect.
- Schema 21 accepts schema 20 with unchanged sequencer choices 1–233; the obsolete final playback mode parameter is ignored by the existing ID-based state completion. Other parameter IDs, ranges, numeric defaults, order and MIDI/sequencer assignments are unchanged.
- Removal-only regression output is bit-identical to v1.52.4 GRANULAR with automated size, density, pitch, mix, direction/speed, length, hold, overdub and recapture. Live GRAIN remains bit-identical. Test OVERDUB 100% to 0% to 100% with different live material: the settled zero setting preserves the captured samples and write pointer, continues playing the loop and resumes recording when raised. At 200 ms/40 Hz the frozen output repeats each buffer pass; at 4 Hz the independent source-position clock repeats its pattern over five passes. This behaviour and the current OVERDUB factory default are unchanged pending user direction, as is the existing long-grain texture. Windows compilation, host state and listening verification remain outstanding. README and Resources unchanged.

## 1.52.4 — Distinct granular resynthesis and true BUFFER wet/dry separation — 27 December 2026

- Correct the v1.52.3 behaviour at normal speed and pitch: aligned overlap-add could reconstruct the captured waveform almost identically regardless of SIZE, DENSITY or RATCHET. GRANULAR now uses a separate musical density clock to select source positions and a subgrain clock to sustain the selected segment with at least three overlapping tapered retriggers when there would otherwise be gaps. A bounded, deterministic stagger prevents coincident clocks from reconstructing transparent playback. Preserve phase through sweeps, already-playing grain envelopes, scan direction, slice rearrangement, pitch and capture transitions. RATCHET, SWING and PROB act on source-position events; probability rejection fades old voices rather than cutting them abruptly.
- DENSITY again represents a rate (Hz of new source positions, raw 1–100; the sustained subgrains have their own overlap rate). SIZE genuinely changes the duration of subgrains. No new control or parameter ID. GRANULAR is the factory playback default for fresh state; existing saved playback modes remain unchanged. SMOOTH still reconstructs the captured waveform for transparent time stretching, so unity speed/pitch can sound unaltered in SMOOTH. Previously saved density values are interpreted as rates rather than relative percentages.
- Separate BUFFER's capture-ready wet fade from the dry coefficient. At settled MIX -100%, the output is exactly the stage input; at 0%, an equal blend; at 100%, only the captured granular/stretch output. With no available capture, full wet is silent after the short enable fade, rather than temporarily substituting live dry audio. No change to the global mix arithmetic or the other modules.
- Verify using deliberately different held and live constant inputs (0.2 and 0.7) in both modes and the production serial chain: dry 0.7, centre 0.45, wet 0.2; full wet before capture and with probability zero is silent. Render repeated supplied dry input at unity speed/pitch: the old engine's outputs were almost identical across 5–500 ms SIZE, density 4–100 and ratchet changes; the new engine produces substantially distinct signals with no near-silent 10 ms windows in these test renders. Constant-signal short-grain coverage, size/density sweeps, multi-rate mono/stereo capture, looping, HOLD and legacy rhythm checks pass; live GRAIN remains bit-identical. Actual Windows/PHI build, listening and real host CPU tests remain outstanding. README and Resources unchanged.

## 1.52.3 — Continuous short-grain BUFFER playback — 27 December 2026

- Change BUFFER Granular DENSITY from absolute grains/second to relative overlap (1–100%, approximately three to seven simultaneous tapered grains in steady operation). Derive the onset interval from the current grain duration; this prevents sparse, click-like isolated grains at very short SIZE and low DENSITY values without forcing a longer minimum SIZE or adding a dry signal. Preserve the original parameter ID, range, step, default, automation/target index and stored numeric values; older BUFFER presets will sound different at the same density. Smooth mode retains its original nominal 80 ms/three-overlap sound and the separate GRAIN engine retains its original absolute/synced density behaviour.
- Smooth SIZE as well as DENSITY and slew upward size changes so the onset rate does not drop before longer grains establish coverage. Preserve continuous scheduler phase, existing tapered envelopes, independent scan/pitch, capture, looping and intentional rhythm/probability settings.
- Place HOLD and LOOP using the HOLD MODE column's horizontal alignment and the exact two PLAYBACK MODE radio-row heights and vertical positions. Keep small solid LEDs and the existing radio style.
- Compare v1.52.2 and this version at 48 kHz using constant input, a test tone and the dry opening of the supplied reference recording. At 5 ms/low density, 576 of 600 old 10 ms constant-input windows were below -60 dBFS; the new version maintains continuous level. In a six-second density/size sweep with pitched, slowed user-provided input, 155 of 600 old windows were below -60 dBFS, versus none in the new version. Abrupt size/density changes and mono/stereo multi-rate capture, hold and loop regression tests pass; live GRAIN remains bit-identical. These results address unintentional gaps, not a guarantee that every audio source or host configuration is click-free. Windows compilation, GUI and listening tests remain outstanding. No README or Resources changes.

## 1.52.2 — BUFFER control alignment — 27 December 2026

- Left-align PLAYBACK MODE with TRIGGER and stack SMOOTH and GRANULAR vertically on the same radio grid. Move the independent HOLD and LOOP LED switches below the HOLD MODE options, preserving native fonts, toggle style and parameter attachments on both BUFFER pages.
- Clarify HOLD help: with OVERDUB at 0% the captured recording is already protected, so HOLD has no audible effect. Manual capture remains available. No changes to audio processing, defaults, parameter IDs, state or preset schema. README and Resources unchanged.

## 1.52.1 — Smoother BUFFER playback and linked FX styling — 27 December 2026

- Replace BUFFER grain edges with zero-slope raised-cosine windows: full Hann overlap in Smooth mode and tapered edges up to 15 ms in Granular mode. Extend recapture retirement to 35 ms with a raised-cosine fade and avoid restarting an in-progress retirement.
- Stitch loop boundaries using two eased, forward-running read heads and a crossfade, rather than blending mirrored audio; use a pitch-scaled 15 ms boundary taper for one-shot playback. Interpolate adjacent fractional-delay kernels continuously, including the wrap between fractional phases. Preserve the existing timing, parameter ranges, control layout and independent live GRAIN algorithm.
- Draw both TUNE/PITCH/HRMNY connectors as single-pixel lines with the unselected FX button outline colour and thickness, spanning only the gaps. Retain linked drag behaviour and original button geometry.
- Dedicated standalone synthetic-tone tests at 48 kHz show reduced peak second-difference discontinuities for looping, short grains with recapture, direction changes with slice scrambling, and reversed pitched playback with changing length. Constant-input recapture and multi-rate mono/stereo tests also pass; original live GRAIN remains bit-identical. Windows compilation and listening tests remain outstanding. No preset schema, parameter ID, README or Resources changes.

## 1.52.0 — Independent BUFFER effect and eleven FX selectors — 27 December 2026

- Separate BUFFER from GRAIN into its own independently enabled, reorderable DSP stage directly after GRAIN in the factory order. Each uses its own rolling history, state, voice pool and mix; share only tested transport/resampling primitives. Restore the original GRAIN single-page layout and full-height activity graph, and avoid allocating its unused capture banks. The original live granular algorithm is unchanged.
- BUFFER has its own centered PITCH and MIX controls, a default Smooth overlapping-window playback mode and optional Granular mode with independent SIZE and DENSITY. Its transport page contains capture, timing, speed, pitch, mix, direction, hold, grid, refresh and overdub; linked TRANSPORT/RHYTHM page selectors group the existing slice/repeat/skip/scramble, ratchet, probability and swing controls without altering the GUI dimensions or knob font. Both pages retain the real capture display, HOLD/LOOP LEDs, CAPTURE and playback mode, and show SIZE/DENSITY (disabled in Smooth mode). The new BUFFER tab LED replaces the old duplicate BUF switch.
- Use longer recapture fades, symmetric crossfaded loop seams, pitch-scaled one-shot boundary tapers and a wet fade when the initial recording becomes available; default new BUFFER instances to 0% OVERDUB and 100% local MIX so manual captures remain audible. Retain quantised/MIDI/transient/manual capture, independent scan/pitch, hold modes, trigger timing and rhythmic manipulation. CAPTURE works with LOOP enabled or disabled. No new fixed signal-path latency, allocations in the audio callback or locks.
- Fit 11 equal 69 x 24 px selector buttons with unchanged 5 px gaps and native 10 px bold type; abbreviate only HARMONY to HRMNY, VOCODER to VCDR and CHANNEL to CHNNL in the bar. Keep full names and tooltips, original themeable cyan power LEDs, drag-swap processing semantics, and a pair of themed lines that follow the linked TUNE/PITCH/HRMNY stage (including during dragging). GUI and browser dimensions unchanged.
- Append five independent BUFFER parameters (four numeric sequencer targets 230–233 and playback mode), retain all previous parameter IDs/order and the original BUF parameter as the new stage's enable. Schema 20 maps all 40,320 old processing ranks to the correct nine-stage order with BUFFER immediately after GRAIN; there are now 362,880 valid processing orders. An old active buffered effect maps to BUFFER instead of processing both stages, with prior pitch, mix, size and density copied to its Granular mode. Old grain-buffer page selection maps to the new BUFFER tab; existing sequencer target IDs remain intact. FX-order automation stored as normalised host values and former shared GRAIN automation may require review; the new DSP is intentionally not a bit-identical replacement for the previous buffered sound.
- Exhaustive order/target checks, multi-rate mono/stereo granular/transport tests and dedicated BUFFER tests pass. Capture with LOOP on replaces held audio; constant-input loop seam and recapture tests verify smooth transitions, and the original production GRAIN output is bit-identical. Address/undefined-behaviour sanitizer checks pass at 16/48/192 kHz; LeakSanitizer was disabled. Windows JUCE compilation, GUI fit, listening tests and host CPU use still require verification. README and Resources unchanged.

## 1.51.2 — Granular transport feedback and button consistency — 26 December 2026

- Clarify BUFFER tooltips with practical activation/dependency information: CAPTURE selects recorded history and restarts playback in every trigger and HOLD mode; LATCH/MOMENTARY apply to the HOLD LED; 100% OVERDUB replaces the recorded material while HOLD or 0% OVERDUB preserves it; SLICES requires rearrangement probabilities to affect audio. Explain density-dependent ratchets/swing, LOOP one-shot stop, GRID wait and independent REFRESH.
- Extend the existing buffer display's real audio-thread snapshot with pending, queued, completed and one-shot stopped states. Briefly show CAPTURED with duration upon actual completion; otherwise display waiting for grid/history, capture progress, pending recapture, playing, held, stopped or buffer off. No extra polling or audio-thread allocation; preserve the original display geometry and theme colours.
- Render CAPTURE and MORPH Wavetable IMPORT as momentary actions through the same standard themed button renderer as SEQ. Reduce CAPTURE to 56 x 18 px, centred within its former footprint; preserve IMPORT's alignment with the waveform dropdown. Draw CARRIER through the same native-font centered heading path as adjacent knobs, without adding a sequencer drag marker or target.
- Verify manual capture under HOLD, quantised capture and actual completion, LOOP stop/restart, stationary scan, OVERDUB replacement/protection, neutral SLICES, rhythmic onset probability, ratchet multiplication and swing intervals in standalone tests. Original GRAIN output remains bit-identical; previous multi-rate, capture and sequencer-target tests pass. No audio algorithm, default setting, parameter ID or preset schema changes. Windows GUI and DAW interaction remain to be verified. README and Resources unchanged.

## 1.51.1 — Granular buffer control layout — 26 December 2026

- Combine LENGTH and LEN SYNC into one rotary with the same orange S LED and label placement as DENSITY. Retain separate milliseconds and beat-division values; toggle sync without losing either setting. Inactive timing edits do not recapture the buffer; synced length continues to follow tempo and time signature.
- Arrange BUF, HOLD and LOOP as independent, solid green 8 px LED switches in a left-aligned column. Use adjacent standard amber radio groups for DIR, TRIGGER and HOLD MODE, keeping their existing DSP choice identities and independent HOLD operation. Replace GRID and REFRESH dropdowns with stepped musical-division rotaries, including Off, immediately to the right of THRESH. Move a smaller CAPTURE button to the right of REFRESH.
- Retain 65 px Grain rotary spacing and native label fonts across five upper and nine lower rotary positions, with measured drag-marker padding. Correct the local heading-width shadowing warning C4456. Keep MAIN, the displays, the original FX bar and GUI dimensions unchanged.
- Append LENGTH SYNC as a boolean host parameter and append three sequencer destinations for the new division controls (227–229). Schema 19 migrates schema 18's combined length choice to the new switch plus musical division, preserving the free length and enabled division. GRID and REFRESH preserve their existing 0–15 choice values; LENGTH's division range is now 1–15, with Off handled by its switch.
- Standalone buffer, sync, multi-rate, chain and sequencer-target tests pass; original GRAIN output remains bit-identical. Windows JUCE build and visual/host interaction tests remain to be done. README and Resources unchanged.

## 1.51.0 — Live granular buffer, rhythmic rearrangement and performance capture — 26 December 2026

- Expand GRAIN with linked MAIN/BUFFER page selectors beneath its activity display, retaining all original controls, native fonts, the ten-button FX selector bar and GUI dimensions. The BUF LED independently activates buffered DSP; merely selecting a page never changes audio. The activity display is shortened only vertically to reserve the shared selector row. The BUFFER display shows actual rolling history, selected capture region, captured waveform, playback and recording positions, capture progress and HOLD status; use the existing themeable Grain forward/reverse colours.
- Add LENGTH (50–8,000 ms), LEN SYNC (straight/triplet divisions and bar lengths, bounded by eight seconds), START (position in up to twelve seconds of live history), signed SPEED (-200–200%, independent of grain pitch), DIR (Forward, Reverse, Ping-Pong), LOOP, HOLD and OVERDUB (0–100%, default 100% for live recording). HOLD protects the captured region from overdubbing without stopping rolling input history; START/LENGTH changes select and recapture a new history region. With BUF disabled the existing live engine is unchanged.
- CAPTURE manually selects the region; TRIGGER provides Manual, MIDI note-on and input transient modes with adjustable THRESH. GRID quantises capture to musical boundaries; REFRESH automatically captures on selected intervals. Both incorporate host tempo/PPQ and time signature, with an internal clock fallback. HOLD MODE supports latching or momentary GUI operation; the hold parameter remains host-automatable and MIDI Learn eligible.
- Add SLICES (1–32), SCRAMBLE, REPEAT, SKIP, RATCHET (1–8), PROB and SWING for buffer-slice rearrangement and rhythmic grain generation. Preserve the original grain size, pitch, position, spray, envelope, glide, snap, feedback, filters, stereo controls, local mix and gain in both workflows. Their playback direction follows the signed scan with independent per-grain reverse probability.
- Use two preallocated capture workspaces and the existing multirate rolling history. Copy the selected region in bounded chunks (up to 256 sample frames per processing sample) so recapture preserves the previous region until ready; short outgoing-grain fades and seam tapers protect transitions. The capture transfer itself takes up to about 31 ms for an eight-second window, excluding host block time and any selected grid wait; the capture location is selected at the trigger. No audio-thread allocation, locks, bulk-copy stalls or added fixed signal-path latency. Keep all captured audio temporary; report a potential infinite VST3 tail when looping or stationary buffer playback is active.
- Append 21 host parameters (including the six choices and three switches) while retaining the prior parameter order and IDs. Append 12 continuous/numeric sequencer destinations 215–226. Structural selectors and switches support host automation and MIDI Learn, not sequencer drag targets; CAPTURE is a momentary runtime action. Schema 18 accepts schema 17 (214 destinations) and the previously verified schemas 16–9. BUFFER page selection is host-instance UI state only. Existing presets default to BUF off.
- Standalone original-GRAIN regression is bit-identical at 16/44.1/48/96/192/384 kHz in mono and stereo. Functional tests verify hold through 16 seconds of silence, signed scan, overdub/hold, one-shot, ping-pong, 3/4 bar capture, manual/grid/MIDI/transient/periodic capture, slice repeat/skip/scramble, probability and ratchets. Address/undefined-behaviour sanitizer checks cover multi-rate extreme modulation, full eight-second capture after ring wrap and rapid recapture; LeakSanitizer is unavailable in this environment. Verify all 226 target identities. Actual Windows JUCE build, GUI appearance, DAW timing/tail handling, audible behaviour and CPU usage require host testing. README and Resources unchanged.

## 1.50.11 — Independent Morph Spectral and Grain display colours — 26 December 2026

- Extend the Wavetable display colour approach to MORPH Spectral and GRAIN: add independent colours for input spectrum, resynthesised spectrum, forward grains and reverse grains (including the corresponding FWD/REV legend). Preserve the original factory inks, opacity, graph geometry, text and shared outline/grid colours.
- Store these four additional roles alongside the Wavetable wave and FFT roles in named XML themes and the complete global active theme. Older themes lacking the roles use factory defaults; no DSP, parameter or preset schema changes. README and Resources unchanged.

## 1.50.10 — Wavetable NOTE availability and display theme colours — 26 December 2026

- Disable and grey out the NOTE knob and heading in Tracked carrier mode, without hiding or resetting the control. Re-enable it in Fixed and MIDI modes, including MIDI's fallback note. Update the enabled state from the existing parameter attachment on mode selection, automation and state recall.
- Add two distinct component theme colours, Wavetable wave display and Wavetable FFT display, for the upper trace and lower spectrum bars respectively. Both default to the original gold (#D2B84F). The existing XML theme and global active-theme store persist both colours; older themes with missing roles use their factory defaults. Keep the display layout, other colours and DSP unchanged.

## 1.50.9 — Wavetable UI consistency and CPU optimisations — 26 December 2026

- Replace the CARRIER dropdown with three standard amber radio options, FIXED, MIDI and TRACKED. Preserve carrier DSP, host automation and MIDI Learn. Remove CARRIER from the sequencer destination list entirely; retain the existing NOTE knob and all other destinations. Schema 17 contains 214 targets. When loading an experimental schema 16 state, discard the removed assignment and translate only the subsequent target indices so that other destinations cannot be redirected accidentally. Previous released schemas retain their existing completion rules.
- Display INT MIX as a bipolar balance with a centre detent and centre-origin radial arc: -100% primary only, 0% equal power, 100% secondary only (when the interval voice is engaged). Preserve the underlying 0–100 power-balance mapping and factory value 35 (-30% in the new signed display). Match the signed host parameter text and its inverse parser.
- Use Transform's existing guarded SteppedComboBox wheel behaviour for WAVEFORM to prevent duplicate same-direction steps. Keep the alphabetical choices, including Triangle, and existing parameter identities.
- Move the dynamic MAIN/ADVANCED caption 10 px right and extend its right-hand connector by exactly 10 px. Leave both radio dots, the waveform graph, native fonts, knob grid and overall GUI width unchanged.
- Cache waveform power and phase data, FFT magnitudes, phase dispersion and spectral weights; remove redundant per-channel calculations and skip neutral or unused work. Repaint the wavetable display only when its published snapshot changes. Retain the FFT size, latency, detector precision, synthesis and envelope behaviour.
- Standalone comparison renders against v1.50.8 (three factory-wave configurations and an imported-waveform change) are bit-identical. Multi-rate mono/stereo regression passes at 16/44.1/48/96/192/384 kHz. Verify all 214 unique sequencer destinations and the schema 16 index translation. Actual Windows JUCE compilation, host wheel events and DAW CPU usage require verification. README and Resources unchanged.

## 1.50.8 — Wavetable carrier, secondary voice and envelope controls — 26 December 2026

- Extend the ADVANCED page to eight evenly spaced columns and two rows, keeping the existing panel dimensions, MAIN page, waveform and import controls, live display and corrected linked page-selector geometry. Retain the original rotary/readout heights, native heading fonts and measured drag-marker room. Pair INTERVAL/INT MIX, CARRIER/NOTE, ATT/REL and DRIFT/DETUNE vertically.
- INT MIX (0–100%, default 35%) controls the secondary/primary carrier power balance. DETUNE (−100 to 100 cents, default 0) offsets the secondary voice from INTERVAL and can create a detuned unison with INTERVAL off. Preserve the existing smooth layer transitions, stereo panning and Nyquist protection.
- CARRIER lists Fixed, MIDI and Tracked alphabetically, with Tracked as factory default. Fixed/MIDI use a destination harmonic grid while retaining the input spectral envelope; NOTE selects C0–C8 (default A3). MIDI uses the most recently held note across channels, returns to earlier held notes on release, honours velocity-zero note-off and channel all-notes-off, and falls back to NOTE when no note is held. Route note events through the existing sample-ordered MIDI loop; synthesise changes at the next FFT frame. A small power-compensated root component preserves the selected note when FFT resolution requires a coarse harmonic grid.
- ATT (AUTO or 1–500 ms) and REL (AUTO or 1–1,000 ms) independently shape spectral-partial and total carrier energy envelopes. AUTO retains the original SMOOTH response; explicit attack overrides EMPHASIS's accelerated attack, and the corrected normalisation preserves explicit envelopes instead of cancelling them. Preserve the last tracked pitch during silent release tails. NOISE retains its original diffuse articulation path.
- DRIFT (0–100%) creates independently moving harmonic pitch variations up to 60 cents in either direction; integrate the drift into the primary and interval phase grids so it remains effective at ROBOT 100%. Zero is neutral and generated VIBRATO remains separate.
- Append seven destinations 209–215 with all previous 208 identities retained. State schema 16 accepts verified schemas 15–9 through the existing factory-default completion loader. No new audio-path latency, MIDI mapping policy changes or DSP changes to other FX. All new controls are automatable, MIDI Learn and sequencer eligible.
- Standalone targeted tests at 48 kHz verify 220 Hz primary/329.6 Hz secondary, +50 cent unison detune, fixed 440 Hz carrier, MIDI priority and release fallback, audible independent amplitude attack/release, and increased frequency variation with DRIFT. Two prior renders are bit-identical with the new controls at factory defaults. Regression passes at 16/44.1/48/96/192/384 kHz, mono and stereo, extreme modulation, graph publication, unchanged latency and AUTO tail. Verify all 215 unique destinations and the original 208-entry prefix. Actual Windows JUCE build, visual layout, host preset recall and host MIDI routing remain unverified. README and Resources unchanged.

## 1.50.7 — Wavetable page selector layout correction — 26 December 2026

- Place both amber page-selector radio dots together on the left, 18 px apart, linked by one horizontal line to a single fixed-position MAIN/ADVANCED caption on their right. Adapt the supplied Radiance reference to the existing row below the waveform display; the dots no longer span the width of the graph.
- Preserve the original display bounds, native fonts, rotary grid, radio selection state, theme colours, parameter identities and all v1.50.6 DSP. No parameter or preset schema changes. README and Resources are untouched.

## 1.50.6 — Wavetable selector and advanced response refinements — 26 December 2026

- Step WAVEFORM by exactly one visible entry per conventional wheel event and use the existing integer-choice attachment for the host parameter. Preserve the seven ordered options, including Triangle, the original IDs, menu selection and automation.
- Replace the separate MAIN/ADVANCED captions with a theme-coloured linked pair of amber radio dots and a single dynamic heading, adapted to the existing horizontal row directly beneath the waveform display. Keep display bounds, fonts at native sizes, knob grid, and per-instance page recall.
- FOCUS now changes the reconstructed low/upper spectral balance in addition to pitch-detector bias. Use smooth bipolar weighting with up to 28 dB relative spectral contrast, existing RMS compensation and attenuation of unwanted diffuse residuals; it is not source separation. Centre restores the previous behaviour.
- FLATTEN averages natural pitch motion more strongly before selecting a held chromatic note and applies additional partial-frequency locking independently of ROBOT. Preserve intentional note changes and generated vibrato. EMPHASIS sharpens peak/weak-partial contrast after waveform expansion, including generated overtones, and accelerates attack response.
- No new parameters, parameter identity or preset schema changes; keep schema 15, all 208 targets, latency, MIDI mapping and theme behaviour. Existing settings with these three controls at zero are bit-identical in the previous screenshot render. Standalone tests confirm increased spectral contrast, stronger vibrato stabilisation and finite modulation, graph, latency and silence at 16/44.1/48/96/192/384 kHz in mono and stereo. Windows/JUCE build, actual GUI wheel behaviour and host listening remain to be verified.
- Keep README and Resources unchanged.

## 1.50.5 — Wavetable secondary voice and spectral shaping — 26 December 2026

- Complete the planned Wavetable ADVANCED controls while keeping the MAIN page, waveform display/import, FX selectors and GUI dimensions unchanged. Arrange the nine advanced controls in five aligned columns and two native-size rotary rows, with related controls paired vertically.
- INTERVAL adds a separately phase-advanced harmonic/metallic reconstruction from -24 to +24 semitones, with OFF at zero. The additional voice receives 35% of carrier power at full engagement; smooth interval transitions, transpose the FM sidebands, and return power to the primary voice near Nyquist.
- SPREAD provides complementary equal-power upper-partial stereo panning without delay or polarity inversion, and opposite panning for the interval voice. The independent bass and fundamental retain their original image; mono operation is unchanged.
- ODD/EVEN is bipolar harmonic balance after waveform expansion, with negative values favouring odd and positive values even harmonics. DETAIL is bipolar frequency-domain resolution shaping: left redistributes spectral-envelope power to nearby harmonic regions; right retains independently resolved close peaks through continuous power reassignment. Zero retains original behaviour and FFT latency is unchanged.
- Append automation/MIDI Learn/sequencer destinations 205–208. State schema 15 accepts schemas 14/13/12/11/10/9 using factory-default completion. Preserve all existing target identities and the GUI-only page selection.
- Standalone tests confirm a bit-for-bit v1.50.4 match for both previous screenshot settings and nonzero previous advanced controls when the new controls are zero. Verify +7/-12-semitone secondary voice, odd/even contrast, stereo/mono behaviour, and positive/negative DETAIL. Mono/stereo checks at 16/44.1/48/96/192/384 kHz pass latency, extreme modulation, live graph and silence. The original 204-target prefix is unchanged. Windows/JUCE build, actual host recall and GUI appearance remain unverified.

## 1.50.4 — Advanced Wavetable controls — 26 December 2026

- Add MAIN and ADVANCED amber radio selectors below the live waveform/spectrum display, keeping the original fourteen controls, waveform selector, import button, FX tabs, plugin dimensions and fonts. The five new knobs occupy an evenly spaced row; only the graph height is reduced to accommodate the page selectors. Page selection is per-instance editor state and does not alter the sound, presets, or modulation.
- FOCUS (bipolar): centre uses the v1.50.3 automatic detector; negative values bias toward bass with a low-passed analysis path, positive toward vocals/midrange through the focused high-pass analysis. This directs pitch estimation, not source separation or an output filter.
- FLATTEN: chromatic pitch hold with note-change hysteresis suppresses natural variation without disabling generated vibrato. Independent P SMOOTH adjusts the automatic pitch time constant in both directions and adds measured-partial smoothing on the positive side.
- EMPHASIS: increase local spectral contrast and respond faster to spectral attacks as emphasis rises. METALLIC: blend independently phase-advanced, stretched inharmonic carriers with power-normalised harmonic carriers and Nyquist protection.
- All five new parameters default to zero; existing settings retain the v1.50.3 sound. Cache cumulative waveform spectral power for reduced repeated calculations. Preserve the fixed shared MORPH latency, other DSP, user waveform data, and no allocations or locks in the audio callback.
- Append sequencer/MIDI Learn/automation destinations 200–204 while retaining all prior indices. State schema 14 accepts verified schemas 13/12/11/10/9 using factory-default completion. MAIN/ADVANCED selection is saved in DAW instance state only.
- A standalone render using the corrected dry loop and previous screenshot settings is bit-identical to v1.50.3 at neutral advanced values. Individual controls change the generated audio; synthetic vibrato tests confirm pitch flattening, and tests at 16/44.1/48/96/192/384 kHz in mono and stereo pass latency, extreme modulation, graph, mode transition and silence checks. All 204 destination IDs and the unchanged 199-entry prefix are verified. Windows/JUCE build, GUI appearance, and actual host recall/listening remain unverified.

## 1.50.3 — Full-spectrum Wavetable reconstruction — 26 December 2026

- Base this release on v1.50.1; the discarded v1.50.2 articulation experiment is not included.
- Replace the 64-partial monophonic RMS-driven bank with a 2,048-point overlap-add spectral sinusoidal engine covering the entire resolvable audio spectrum. Reconstruct local frequency-region energy, including when pitch tracking is uncertain, and distribute waveform-derived overtones from each occupied region rather than only the detected fundamental.
- Combine broad and focused pitch detection automatically; retain an independent low-frequency region and a fallback carrier grid. ROBOT tightens harmonic frequency and phase alignment; SMOOTH controls spectral amplitude movement independently of internal pitch smoothing. Keep phase warp, spectrum tilt, formant remapping, waveform import, audio-rate FM sidebands, vibrato and sub octave.
- NOISE now retains only diffuse upper-frequency articulation, never the whole unpitched waveform. Add phase dispersion and stereo-linked soft peak protection before GAIN to control excessively sharp resynthesis peaks.
- Preserve the existing 2,048-sample MORPH delay via parallel aligned reconstruction and the existing Spectral delay; unchanged total chain latency, GUI layout, parameter identities, state schema, user waveform format and other modes.
- Corrected 48 kHz dry-loop standalone rendering at the supplied screenshot settings: energy above 300 Hz rises from approximately 3.8% (v1.50.1) to 32.6%; the reconstructed waveform is substantially less correlated with the latency-aligned original. This is an engineering comparison, not a vocal-isolation or subjective sound-quality test.
- Standalone tests pass at 16/44.1/48/96/192/384 kHz in mono and stereo, including exact neutral latency, extreme automation, graph snapshots, mode transitions and silence. Representative non-Wavetable chain output is bit-identical to v1.50.1. Windows/JUCE build and listening in PHI remain unverified.

## 1.50.1 — Windows wavetable import build fix — 26 December 2026

- Resolve MSVC C2589 in WAV import by using JUCE jmin/jmax instead of the Windows-conflicting std::min/std::max calls. Preserve the interpolation and waveform import behaviour.
- The build batch now reads the version directly from CMake, including v1.50.1. No DSP or preset schema changes.

## 1.50.0 — Wavetable vocal resynthesis — 26 December 2026

- Add Wavetable as MORPH's fifth mode with the existing three-panel layout, native caption fonts, centred drag headings, independent waveform choice and IMPORT button. Keep all ten FX buttons and existing GUI width.
- Add pitch-tracked analysis/resynthesis of up to 64 harmonics, adjustable harmonic quantisation, spectral morphing, shape, phase warp, envelope smoothing, formant shift, unvoiced retention, audio-rate FM, generated vibrato, sub octave and wet gain/blend. Vibrato uses the separate free/straight/triplet host-sync controls.
- Include six original factory waveforms and a single-cycle WAV importer. Store one validated 1,024-sample User waveform and its name inside each effect preset and DAW project; no external file is needed for recall. The audio thread receives prepared coefficients through a lock-free mailbox. User defaults to Sine when not imported.
- Draw live resynthesised waveform and partial amplitudes only when requested. Preserve the existing fixed MORPH latency, FX reordering, other engines and global theme behaviour.
- Append 17 parameter/target identities (183–199). State schema 13 accepts schemas 12, 11, 10 and 9, completing the new fields from factory defaults. MIDI assignments remain project-instance-only.
- Standalone engine and chain tests at multiple rates confirm factory/user waveform differences, neutral morph, fixed latency, finite extreme settings and waveform codec validation. Windows/JUCE compilation, visual layout and actual host/preset testing remain outstanding.

## 1.49.1 — FX order drag, centred headings and warning fix — 26 December 2026

- Resolve MSVC C4244 by resetting the float wet amount and double phase separately. Centre native-size Spectral and Talk Box captions independently of the preceding sequencer drag marker; keep the rest of the interface unchanged.
- Port Dynamis’s caption drag gesture, four-pixel threshold, floating button snapshot, destination outline and swap-on-release behaviour to Transform. The independent power LEDs remain unchanged.
- Give Transform eight reorderable processing stages (40,320 permutations) across ten buttons. TUNE/PITCH/HARMONY stay together as one movable linked group; factory tab order reflects the existing signal flow. Keep their shared pitch analysis and processing relationship.
- Persist the processing order with instance and effect preset state as an automatable integer; schema 12 accepts schema 11, 10 and 9, preserving factory order for older states.
- Fade to latency-aligned gate-conditioned input before switching, then hold through the fixed delay and fade back. Independently delay original dry and dynamically align the internal/external Vocoder carrier to preceding stages without allocating on the audio thread or changing reported latency.
- Standalone tests verify all 40,320 orders, every slot swap, group adjacency, delay alignment, and changed DSP output after swapping noncommuting effects. Windows/JUCE build and visual host testing outstanding.

## 1.49.0 — Spectral resynthesis and Talk Box — 26 December 2026

- Add Spectral as the fourth MORPH radio option and Talk Box as the fifth VOCODER mode option; retain the existing algorithms, module power controls, ten-button layout and GUI width.
- Add independent FFT resynthesis, frequency/level selection, per-bin attack/release, dissolve randomisation, tempo-synced rate, stereo unlinking and phase manipulation, low pass, local blend and wet gain. The live graph uses real audio-thread spectral data.
- Add input-driven four-formant vowel morphing, formant shift, resonance, bandwidth, level-triggered envelope, six modulation waveforms, synced/free rate and local mix. No carrier or MIDI notes are needed.
- Match Dynamis FX LED colour #42D6FF. Preserve size and hit area. Append 30 independent destinations (182 total), schema 11 with schema 10/9 compatibility, unchanged prior IDs and defaults.
- Add a constant compensated 2,048-sample spectral stage to the existing latency (4,096 total at 48 kHz); preserve dry and carrier alignment. Existing DSP engines are unchanged except for new mode names.
- Standalone C++ engine tests passed; Windows/JUCE build and live host/visual tests outstanding.

## 1.48.0 — Template v0.1.80 sequencer, Gate and complete global themes — 17 December 2026

- Transfer Template's three-bank sequencer and shared panel geometry, bank power and Sine defaults, per-target Depth/Phase, exclusive ownership and Keep/Move transfer, independent Gate clock and coherent markers.
- Add 1–100 ms GT ATT/GT REL and the exact two-stage S-shaped route envelopes, smooth outgoing route fades, dimming and consistent USER/arrow rendering. Preserve the ten effect engines and their existing controls and 8 px module power LEDs.
- Preserve all 138 original target choices and append 14 shared destinations (152 total). Adopt the Template compatible-state loader, schema 10, and verified schema 9 compatibility; preserve per-instance MIDI/zoom/module state and factory-complete INIT without overwriting existing files.
- Adopt Template's full-range artwork/gradient blend, outline-free 7 px bar, Hide Bar and fixed bank colours; prefer Resources/background.png, with existing JPEG fallback.
- Use Simulant's complete global active-theme store, including named association, all colours, THEME position and Hide Bar; named files only change on explicit Save. Restore the active theme for new instances and after host restart.
- Retain the user's current README layout and update applicable guidance. Source comparison and standalone shared sequencer/Gate tests passed; Windows/JUCE build and DAW validation outstanding.

## 1.47.6 — FX power LED size — 12 December 2026

- Reduce all ten effect-tab power LEDs from 9 px to 8 px using one shared diameter for drawing and hit-testing. Preserve tab geometry, fonts, colours, glow and power behaviour. No DSP or state schema changes.

## 1.47.5 — GRAIN sync heading, triplets and full help names — 12 December 2026

- Give the S heading explicit padding-free bounds and disable horizontal compression. Measure full GRAIN captions including their drag marker and reserve sufficient space at native font size.
- Add all six triplet DENSITY divisions interleaved with the existing straight divisions; retain the quarter-note default and separate free rate. Update host and editor text conversion and schema to 9 without migration.
- Use full parameter names in knob/label help, including POSITION, FEEDBACK, LOW CUT, HIGH CUT, variation names and DENSITY SYNC; expand abbreviated rotary help names elsewhere without changing their visible captions.

## 1.47.4 — GRAIN density sync and glide — 12 December 2026

- Replace the SYNC rotary with an 8 px orange S LED beside DENSITY; retain separate saved free-rate and clock-division settings, with the existing six divisions.
- Add bipolar GLIDE (-24 to 24 st) above SNAP. Bend pitch during each new grain using bounded source history and a cached rate multiplier; zero retains the previous constant-pitch processing.
- Append density division and GLIDE sequencer targets 137–138; sync remains target 134 as a boolean. Increment development schema to 8 without migration. Keep the display, other control pairs and unrelated modules unchanged.

## 1.47.3 — GRAIN activity visibility and paired layout — 12 December 2026

- Retain actual short-grain onsets between requested snapshots and briefly hold visible grain marks; show the true active count separately. Expand recent history with a fixed logarithmic axis and clearer minimum mark sizes. No audio processing changes.
- Shorten POS, FDBK, LO CUT and HI CUT labels; arrange all twenty controls in vertical functional pairs without changing dimensions or IDs.

## 1.47.2 — GRAIN activity and expanded controls — 12 December 2026

- Add a left-hand theme-responsive live grain display fed by requested lock-free audio-block snapshots.
- Add host-tempo onset rate SYNC, interval SNAP and stereo PAN, with neutral defaults and appended targets 134–136.
- Use two ten-column compact rows without changing rotary heights, existing label fonts or module tabs. Increment development state schema to 7.
- Defer other proposed controls rather than overcrowding the existing panel.

## 1.47.1 — Compiler warning fix — 12 December 2026

- Rename the local GRAIN parameter descriptor to avoid shadowing the editor constructor parameter (MSVC C4457). No functional changes.

## 1.47.0 — GRAIN granular resynthesis — 12 December 2026

- Added independent continuous granular resynthesis module after FREEZE, with 17 saved, automatable controls and sequencer targets 117–133.
- Retained the single-row module bar, ten equal 76 px tabs, 5 px gaps, original fonts and power LED dimensions; draw module text without font fitting.
- Added bounded grain scheduling, multirate anti-alias filtering and cached windowed-sinc playback, randomisation, envelopes, stereo distribution, feedback, filtering, gain and smoothed dry/wet mixing.
- Incremented development state schema to 6; no migration from obsolete development states. Existing module DSP unchanged.

## 1.46.0 — Template v0.1.57 sequencer and MIDI consistency — 12 December 2026

- Port Template’s positive DEPTH expansion, small bipolar DEPTH/OFFSET rotaries and exact 68 px spacing; centre reads 0%. Add live step value help, arrow cursor, scrolling and Shift precision in all three polarity modes.
- Add note-triggered ONCE direction, with sorted display choices and non-wrapping playback/gate; retain Transform’s 116 targets and existing module routing.
- Use signed MIX display, shared header placement, preset browser geometry and 46 px SEQ button with independent green 8 px power LED; panel ON is green and HOST SYNC orange. Match MIDI Map active/inactive icon colours to the preset icon.
- Save MIDI Learn assignments in individual DAW instance state only. Ignore legacy global mapping files, isolate presets, notify the host on changes and retain lock-free audio capture. Use the shared outline-based MIDI Learn cursor.
- Use CMake 4.5.1 at the shared tools location. Retain JUCE 9.0.4, Transform-specific module DSP and Resources. Windows build and DAW checks outstanding.

## 1.45.0 — Shared theme, zoom and sequencer interface consistency — 8 December 2026

- Port Template v0.1.41 Theme Editor verbatim: XML-only themes, recursive Load menu, associated-file Save confirmation, scaled floating window and editable hex preview.
- Match Template zoom popup header sizing, native typography, row geometry and current zoom display; retain Transform palette and instance/default zoom storage.
- Match MIDI Map glyph colour to the preset icon; reduce Animate, Host Sync and Bipolar LEDs to the shared 8 px diameter (ON remains 10 px).
- Replace the cycling Gate Mode control with four vertically arranged, mutually exclusive amber radio choices without a heading; retain the existing host parameter and MIDI mapping.
- No DSP changes. Windows build and host visual/interaction checks remain pending.

## 1.44.1 — Component theme editor and HSL MIDI Learn exclusion — 3 December 2026

- Ported Template v0.1.34 floating Theme Editor, 40-role palette, XML storage and independent gradient endpoints; adapted Transform-specific module controls, tuner, reduction meters and header spacing.
- Retained Transform factory accent, sequencer HSL behaviour and existing artwork mapping.
- Excluded HUE, SAT and LUM from MIDI Learn, including restored MIDI mappings; retained host parameters and colour reset/lock behaviour.
- Matched shared preset and sequence chooser lifecycle for floating-window stacking.

## 1.44.0 — Template v0.1.28 interface consistency — 1 December 2026

- Port absolute CC MIDI Learn for STEPS and GATE nudge arrow pairs; one position increment rotates one cell, with no movement during learning.
- Match target depth colour to the theme accent and restrict LED-label hit areas to the visible span.
- Port preset overwrite confirmation and Copy/Paste/Delete menu with Recycle Bin deletion, including editor-safe modal cleanup.
- Preserve DSP, parameter schema, existing MIDI IDs, layout and resources. Windows and host verification pending.

## 1.43.25 — Resize tracking compile fix — 28 November 2026

- Restore editor-width tracking for the zoom information display, without changing the global default zoom on ordinary resizing. Fix MSVC C2065 in PluginEditor.cpp. Preserve all other functionality.

## 1.43.24 — Sequencer colour lock position — 28 November 2026

- Move the shared HSL padlock immediately to the right of the LUM label, keeping its size, appearance and behaviour unchanged. Trim the LUM tooltip hit area to avoid covering the button. No DSP or parameter changes.

## 1.43.23 — Instance zoom, sequencer colour lock and waveform MIDI Learn — 28 November 2026

- Restore the compact Dusk zoom menu geometry (75 px minimum width, 19 px rows), retaining the shared theme-coloured renderer and GUI Zoom title. Store zoom in DAW instance state; Set as Default explicitly changes the starting zoom in Settings.ini. Effect presets do not alter zoom.
- Add a shared HUE/SAT/LUM padlock for the user default colour. Preserve the colour while locked when loading effect presets, track exact matches, and restore the actual colour with DAW state.
- Add processor-side MIDI Learn actions for WAVEFORM and USER, independent of editor lifetime. Use the same sequence loading path for manual and CC selection; refresh the sorted USER file list and avoid repeated loads of the same item.
- No audio DSP or parameter-layout changes. Windows compilation, host interaction and visual checks remain outstanding.

## 1.43.22 — Zoom and sequencer dropdowns — 28 November 2026

- Use the shared popup font and renderer with a 148 px minimum width and 22 px item height at 100% zoom. Retain the GUI Zoom heading and current theme border. Use a transparent, logo-sized button with a hand cursor and native popup dismissal; second click closes the menu.
- Use one stepped dropdown implementation throughout, including WAVEFORM, USER and DIRECTION. Keep actual selected items visible and preserve a USER selection after refresh only if the corresponding sequence still exists.
- No DSP or parameter changes. Windows build and actual host interaction require verification.

## 1.43.21 — Popup theme initialisation — 26 November 2026

- Initialise every popup LookAndFeel instance from the current theme accent rather than a stale hard-coded lilac colour. The GUI Zoom menu and sequencer popups now use the petrol green border from their first opening, including after editor recreation. No DSP or parameter changes.

## 1.43.20 — Dark petrol green theme — 26 November 2026

- Use wallpaper-sampled dark petrol green RGB 12, 67, 70 (#0C4346) for the panel surrounds, colour bar, popup menu borders and README release/download badge. Preserve all other GUI and DSP behaviour.

## 1.43.19 — Green theme — 26 November 2026

- Replace the violet-blue theme accent with wallpaper-sampled dark green RGB 49, 96, 64 (#316040) for both panel surrounds, the colour bar and popup menu borders. Match the README release/download badge to the same colour. Preserve theme transitions, sequencer colours, control layouts and DSP.

## 1.43.18 — PNG logo — 26 November 2026

- Replace the required SVG logo with `Resources/logo.png`, embedded at build time and decoded into an editor-owned drawable. Preserve logo placement, aspect ratio, transparency and GUI Zoom interaction. Retain zoom access via a text fallback if image decoding fails. No DSP or parameter changes.

## 1.43.17 — Compact knob alignment — 26 November 2026

- Align HARMONY and VOCODER compact knob rows with FREEZE at y=103 and 169; retain horizontal positions, panel geometry and fonts. Match HARMONY value-box height to FREEZE for consistent rotary and readout alignment.
- Use the theme accent #6060C0 for the README release download badge. No DSP or parameter changes.

## 1.43.16 — FREEZE panel spacing — 26 November 2026

- Equalise both FREEZE selector panels at 116 px; retain the 6 px gaps and recenter the existing two-row knob grid within the remaining 574 px panel. No DSP or parameter changes.

## 1.43.15 — FREEZE selector layout — 26 November 2026

- Group ALGORITHM with DIRECTION and MODE with VOICES; align headings, radio rows and LED/text columns.
- Show VOICES only in Micro-loop MIDI mode, retaining the selected voice mode when hidden. DSP and parameter definitions unchanged.

## 1.43.14 — Micro-loop voice modes and interface refinement — 26 November 2026

- Added last-note-priority Mono and Legato Micro-loop MIDI voice modes and sequencer/MIDI-learnable GLIDE (0–500 ms). Poly remains the default.
- Moved FREQ SYNC beneath DELAY and tidied SIDEBAND spacing.
- Reformatted README into shorter paragraphs and module-specific sections.
- Retained existing PITCH algorithms and control availability.

## 1.43.13 — Enable module randomisation — 26 November 2026

- Enable the reserved main Randomise button and generate new values for the selected module’s visible, enabled rotary parameters using their actual parameter ranges and host gestures. Preserve power/modes, inactive harmony voices, MIX/OUT, gain staging, tuning reference, noise gate, MIDI mappings, saved presets and sequencer settings; limit random feedback, voice levels, EQ boosts and blend.
- All DSP and unrelated GUI remain unchanged.

## 1.43.12 — Alternator and relative frequency shift — 26 November 2026

- Add an optional PITCH Alternator engine using alternating positive/negative manual pitch ratios and pitch-aligned overlapping grains.
- Add FREQ RELATIVE selector and independent SHIFT percentage (±200% of detected fundamental); retains fixed-Hz SHIFT separately. MIDI Learn and sequencer target registration included.
- Match the off-state Randomise, MIDI Learn and SEQ foreground colour to the knob-label grey. Randomise remains reserved and disabled.
- FREEZE and other engines unchanged.

## 1.43.11 — Micro-loop sound refinement — 26 November 2026

- Replace linear seam correction with a smooth overlapping periodic waveform, cubic interpolation and frequency-aware periodic smoothing. Improve capture selection around POSITION using energy and endpoint matching; wait for useful transient audio.
- Smooth pitch/formant/SMOOTH changes, lengthen Live capture crossfades and shape note envelopes. Remove DC before each voice envelope. Cache stable cycles incrementally to reduce held-note processing costs; no new parameters or reported latency.
- Granular and Shaker remain sample-exact in standalone comparisons. All four sample rates, mono/stereo integration, extreme control changes and targeted sanitizer checks passed. Windows VST3 build, listening quality and PHI CPU remain unverified.

## 1.43.10 — MIDI Learn and bypass separation — 26 November 2026

- Keep the existing internal power parameter ID and state, but do not advertise it as the native VST3 bypass flag. JUCE supplies a separate native host bypass; both existing processing callbacks capture MIDI CCs before processing or early return. Native bypass still depends on the host delivering callbacks and MIDI.
- Retain existing DSP, MIDI mapping storage and CC capture implementation. Host parameter display name is Internal Bypass.
- Update reusable AGENTS.md and README. Windows compilation and actual PHI bypass/CC routing require verification.

## 1.43.9 — Creative FREEZE algorithms — 26 November 2026

- Add Micro-loop pitched waveform capture and audio-driven Shaker percussion, selectable alongside the original Granular algorithm.
- Add FORMANT, ATTACK and RELEASE as continuous targets; new algorithm choice uses the standard radio controls and MIDI Learn registration.
- Arrange FREEZE in three panels with compact two-row knobs; dim inapplicable controls.
- Use the existing capture storage and preallocated per-voice waveform tables. No additional reported latency. Algorithm changes reset the capture.

## 1.43.8 — Muted MIDI socket icon — 26 November 2026

- Use the same grey as the knob labels for the MIDI socket in both states. Leave the vector geometry, button styling, MIDI Learn implementation and DSP unchanged.
- Update the reusable AGENTS.md MIDI Learn instructions.

## 1.43.7 — Crisp MIDI Learn icon — 26 November 2026

- Replace the embedded raster MIDI socket with a directly rendered vector outline and five larger pin dots. Preserve the 26 px button, white icon, position and existing on/off styling. No image cache or persistent artwork object.
- No changes to MIDI mappings, DSP or controls. Windows visual verification outstanding.

## 1.43.6 — MIDI Learn and mouse gesture refinement — 26 November 2026

- Left-button-only saved-preset double-click reset; middle-click Init reset retained.
- Add host-delivered MIDI CC learning, exact supplied MIDI socket PNG, highlighted eligible controls and bottom-centred CC badges. Global settings file, independent of presets; message-thread parameter updates, no file operations in the audio callback.
- Apply the gold active style to Preset Browser, SEQ and Start/End Link, leaving their off appearance unchanged.
- C++17 mock tests passed for the extracted processor mapping methods: capture, learning, stepped values, reassignment, reserved CCs, persistence, and clearing. Source comparison confirmed unchanged DSP and parameter layout. Windows JUCE build, real controller routing, visual appearance and host shutdown require verification.

## 1.43.5 - Vocoder overload and idle-state correction - 26 November 2026

- Add input headroom conditioning above unity and stereo-linked wet gain protection with an 80 ms recovery, retaining the SIMD bank. Wet peaks are limited to 0.90 before the note gate and master output. Normal levels below the protection threshold are not reduced.
- Clear filter and carrier state once when the wet path sleeps; discard released MIDI voices during idle and after the note gate closes. Preserve held MIDI notes and dry BLEND behaviour.
- Standalone tests reproduced over-full-scale output in 1.43.4. Corrected engine passed four-rate, mono/stereo, all-carrier, extreme control, rapid note and silence tests; targeted 48 kHz ASan/UBSan passed. In-host burst and release hiss still require verification.

## 1.43.4 — Restored vocoder controls — 26 November 2026

- Restored SHIFT, CONTOUR, COMPAND, MOD IN, CAR IN, HARMONIC and SUB from the earlier expanded vocoder, retaining the SIMD filter bank and shared spectral analysis of 1.43.3. New controls default to neutral.
- Restored the two-row, sixteen-knob layout while retaining the existing CARRIER/BANDS panel and all other module layouts. DETUNE and SUB are inactive for non-pitched carriers.
- Appended seven sequencer targets without changing existing target indices. Parameter reset gestures use existing handling.
- Standalone neutral-output comparisons, parameter response and MIDI note-release checks passed at 44.1, 48, 96 and 192 kHz. Actual host performance and Windows build require verification.

## 1.43.3 — Shared spectral analysis and vectorised vocoder — 26 November 2026

- Share forward FFT and magnitude analysis between the lead, corrected reference and harmony voices only when the prepared windowed input is byte-identical. Each voice retains independent pitch/formant synthesis, phase history and overlap-add. Feedback uses independent analysis. Cache storage is per instance and preallocated, with no audio-thread allocation or shared static state.
- Vectorise the vocoder's modulator and carrier filters, envelope followers and carrier equalisation in groups of four bands using baseline Windows x64 SSE. Preserve band summation order, all six band counts, note gating, parameters and latency.
- Standalone sample-exact comparisons with 1.43.2: 52 original module/rate scenarios, 36 additional scenarios including single notes, four-note input, silence and changing band counts/carriers/harmony activation, and 24 recording scenarios at 44.1, 48, 96 and 192 kHz. Eight targeted mono/stereo ASan/UBSan scenarios passed; a longer sanitizer run exceeded the time limit and was not completed.
- Median of three alternating standalone 48 kHz runs with all effects active, four audible harmony voices and 48 vocoder bands: 32.1% lower elapsed time on a single-note workload, 32.7% on a four-note workload; 99th-percentile 128-sample block times 24.4% and 22.7% lower respectively. Isolated vocoder workload 67.3% lower. These are synthetic Linux C++ benchmarks, not PHI CPU measurements. Actual Windows build, host CPU and listening verification outstanding.

## 1.43.2 — Real FFT and GUI efficiency — 26 November 2026

- Replace the full complex FFT in the common spectral engine with a packed real FFT using N/2 complex butterflies in both directions. Preserve N-point spectral resolution, hop, window, phase locking, formant shaping and latency; no new audio-thread allocations. Numerical round-off can change peak/tracking decisions.
- Repaint the sequencer graph and target list only when their displayed parameter values or active step change (existing interaction, resizing and colour repaint paths retained). Read target assignments once per highlight pass and avoid polling animation for non-visible main controls. No layout, parameter or sequencer DSP changes.
- Standalone stereo comparison at 44.1, 48, 96 and 192 kHz: all 52 half-second synthetic scenarios finite; 52 shorter ASan/UBSan scenarios passed. Two seconds of the supplied recording at all four rates, six configurations per rate, yielded RMS differences between -123 and -84.9 dB relative to baseline output. One synthetic all-active 96 kHz scenario differed by -39.9 dB relative to output RMS because the serial nonlinear/pitch-tracking stages magnify small spectral differences; not a sample-exact replacement. Three-run median 48 kHz standalone benchmark (four active harmony voices) showed 26.5% PITCH, 26.1% HARMONY and 22.9% all-active Chords elapsed-time reduction. GUI CPU and Windows VST3/PHI operation not measured.

## 1.43.1 — DSP efficiency and darker theme — 26 November 2026

- Darken the common theme colour to RGB 96, 96, 192 (#6060C0), retaining theme blend, bar opacity and sequencer colours.
- Phase-locked spectral processing (TUNE, Chords PITCH and HARMONY): determine instantaneous frequencies only for spectral peaks, reuse magnitude calculations during transient analysis, retain previous complex bins, and rotate each peak region with one common complex rotation instead of converting each bin to polar coordinates. Same FFT size, overlap, formant envelope and phase-lock algorithm; small floating-point differences are expected.
- Vectorise independent YIN squared differences using baseline x64 SSE instructions, retaining ordered scalar accumulation. Simplify serial engine dispatch without skipping fade-outs; eliminate redundant circular-buffer divisions in HARMONY and FREEZE, share stereo grain interpolation indices, and precompute constant MORPH harmonic weights.
- Standalone four-rate stereo module-chain regression (44.1, 48, 96 and 192 kHz): all finite; spectral output differences approximately -138 dB or lower relative to signal RMS for isolated TUNE/PITCH/HARMONY in the tested material; stacked effects amplify numerical differences. Shorter ASan/UBSan suite completed all 52 scenarios. No parameter or latency changes. Three-run median 48 kHz Linux C++ benchmark showed approximately 9% lower elapsed time for one all-active Chords scenario, not a Windows/PHI CPU measurement. Actual VST3 compilation, DAW audio, automation and host shutdown remain to be verified.

## 1.43.0 — Version scheme, Init reset, theme and reusable instructions — 26 November 2026

- Adopt v1.43.0 as the version baseline; future builds increment the version.
- Middle-click main and sequencer rotary/slider controls and target depth knobs to reset the individual parameter to its actual Init default. Double-click restores the saved state; THEME resets to 50% with either gesture.
- Add GUI Zoom section heading. Change the theme surround, colour bar and menu borders to RGB 128, 128, 255; preserve sequencer accent colours and theme opacity curves.
- Rework AGENTS.md into a reusable plugin development template without plugin-specific layout or DSP instructions. Preserve mandatory host shutdown tests. No DSP or parameter schema changes. Windows build, mouse gesture, menu appearance and host shutdown verification outstanding.

## 0.1.43 — Background image lifetime and host shutdown — 26 November 2026

- Replace the function-local static JUCE background image with a single editor-owned image decoded during construction. The sequencer borrows the same image; its lifetime ends before the editor releases the image. Preserve artwork mapping, THEME opacity, missing-image fallback and build-time embedding. No ImageCache or process-lifetime graphics resource.
- Add permanent resource-lifetime and clean host-exit regression requirements to AGENTS.md. Static ownership and source-diff checks only; Windows build and PHI/SAVIHost process-exit verification outstanding.

## 0.1.42 — Background artwork and theme bar — 25 November 2026

- Optionally embed Resources/transform_background.jpg at build time; one 910 × 470 mapping clipped to the two surrounds, with independent rounded edges and the existing 8 px gap. Dark control panels remain opaque. Missing or invalid artwork falls back to charcoal.
- THEME: artwork at 0%, charcoal at 50%, original blue at 100%; colour bar opacity rises linearly to 100% at 50% and stays there. New default and double-click reset are 50%; saved GUI settings are retained. No audio or parameter changes. Windows build and in-host visual verification outstanding.

## 0.1.41 — Layout corrections — 25 November 2026

- Align DE-ESS MONITOR radio LEDs and labels with MODE. Resize TUNE SCALE to 144 × 20 px, preserving its aspect ratio and matching sequencer dropdown height; place its label to the left while retaining dropdown centring. No DSP or parameter changes. Windows build and GUI verification outstanding.

## 0.1.40 — Module layout and tooltip refinements — 25 November 2026

- TUNE: replace KEY dropdown with stepped note-name knob using the same parameter; centre SCALE under tuner, split controls into two panels. Centre radio groups in PITCH, FREQ, HARMONY, VOCODER, MORPH and DE-ESS; move FREQ SYNC into its selector panel. Separate FREEZE direction choices and centre knob row. Centre both gain-reduction bars, spell out Gain Reduction, and space labels equally. Preserve GATE and INT captions while expanding their help prefixes to NOISE GATE and INTERVAL.
- UI-only: processor, DSP, sequencer and parameter definitions unchanged. Windows compilation and DAW layout verification outstanding.

## 0.1.39 — CHANNEL refinement — 25 November 2026

- Add compressor threshold, ratio, attack and release, post-EQ soft saturation and a compressor gain-reduction meter. Five new saved/automatable sequencer targets 100–104. Two 406 px panels with a 6 px gap, six full-size knobs per panel; remove redundant CHANNEL heading. COMP retains its amount and automatic makeup behaviour; the ratio scales makeup. No added reported latency.
- Standalone C++17 and integrated module-chain tests at 44.1, 48, 96 and 192 kHz: all five parameter responses, neutral and 1:1 exact passthrough, saturation-only path, 64 extreme combinations per rate, bypass and GR routing. AddressSanitizer/UBSan passed. Static parameter and geometry checks passed. Windows compilation, host automation, GUI appearance, subjective listening and CPU usage remain unverified.

## 0.1.38 — DE-ESS refinement — 25 November 2026

- Add adjustable detection bandwidth (25–200%, default 100%) and adaptive body-relative threshold (0–100%, default 0%); both saved, automatable and available as sequencer targets 98–99. Centre-normalised variable-Q filter preserves the previous detector at neutral settings.
- Replace MODE and MONITOR dropdowns with amber radio LEDs in a dedicated left panel; seven full-size knobs in a centred row, remove the redundant module heading and add an internal gain-reduction meter with peak decay.
- Standalone C++17 tests at 44.1, 48, 96 and 192 kHz: 760,200 exact baseline comparisons, bandwidth and adaptation response, attenuation limits, bypass, complementary monitor, extreme combinations and module-chain meter routing. AddressSanitizer/UBSan passed. Windows compilation, host automation, GUI appearance and subjective listening remain unverified.

## 0.1.37 — MORPH wet-only routing correction — 25 November 2026

- Separate dry/wet blend from pitch confidence. When pitch detection is unavailable, fade the resynthesis to silence instead of passing dry audio at full BLEND. At partial BLEND the dry proportion is independent of pitch detection; the existing 20 ms enable/bypass fade remains.
- Standalone C++17 tests at 44.1, 48, 96 and 192 kHz passed for all three modes, 0/50/100% blend, unpitched input, voiced resynthesis, note loss, bypass and standalone module-chain routing. Windows build and in-host verification remain outstanding.

## 0.1.36 — FREQ stereo, PITCH Granular and MORPH refinement — 25 November 2026

- Restore Granular as the original waveform-aligned pitch algorithm; add distinct Textures with longer grains, four-way overlap and smoother windows. Six radio choices.
- Add Stereo sideband (left lower, right upper; mono lower), retain existing three sidebands. FREQ and MORPH use the same two-panel geometry and nine-knob grid as PITCH; green SYNC centred above DELAY.
- MORPH: Additive, Reed and Metallic modes; density, spectral smear, timbre modulation rate and depth. Four new sequencer targets 94–97.
- Standalone tests at 44.1, 48, 96 and 192 kHz: stereo sideband separation, distinct Granular/Textures and MORPH mode outputs, all four MORPH control responses. Existing five pitch modes and three frequency sidebands match v0.1.35 in 3,648,960 compared float samples. Windows build, DAW appearance, listening and CPU usage remain unverified.

## 0.1.35 — PITCH radio selector layout — 25 November 2026

- Replace ALGORITHM dropdown with five mutually exclusive amber radio LEDs in a dedicated left panel, matching VOCODER/HARMONY. Keep the current parameter and algorithm order, host automation and state attachment.
- Centre the nine full-size PITCH knobs in the right panel using VOCODER geometry; BLEND remains last. FREQ layout and all processor/DSP sources are unchanged.
- Static source and geometry checks passed; Windows compilation and host GUI verification remain outstanding.

## 0.1.34 — Five PITCH algorithms — 25 November 2026

- Retain the existing phase-locked spectral, pitch-synchronous vocal and waveform-aligned granular engines as Chords, Vocal and Textures respectively. Chords remains the default. Add Bass and Beats to the existing ALGORITHM selector without changing the shared PITCH/FREQ knob geometry.
- Bass uses an independent low-range configuration of the existing pitch detector (nominal 20–500 Hz, 50 ms comparison window), long period-adaptive grains and a wider bounded waveform-alignment search. Default TUNE/HARMONY/MORPH detector behaviour is unchanged.
- Beats uses short grains and stereo-linked transient detection at the latency-aligned input. Retain a brief, smoothed original attack overlay; TRANSIENT controls its intensity. FORMANT/PRESERVE remain Chords-only; TRANSIENT is enabled in Chords and Beats.
- No additional reported latency, audio-thread allocations or migration code. Selected modes only; feedback uses the same selected algorithm. Standalone Lead tests at 44.1, 48, 96 and 192 kHz verified Bass octave transposition at 30.87, 41.2 and 82.4 Hz, Beats/Textures output differences, TRANSIENT response and finite output at high feedback. All 1,596,420 compared float samples (stereo, three original algorithms, four rates) match v0.1.33 exactly. ASan/UBSan mode-switch/feedback smoke tests passed. Windows compilation, in-host listening and CPU measurements remain unverified.

## 0.1.33 — Simplified VOCODER — 25 November 2026

- Restore the v0.1.31 vocoder DSP and original nine effect knobs. Remove SHIFT, CONTOUR, COMPAND, MOD IN, CAR IN, HARMONIC and SUB from the current parameter layout and sequencer targets. No legacy migration code.
- Retain v0.1.32 CARRIER radio LEDs, stepped BANDS rotary and separate left panel, including BANDS sequencing. Centre nine full-size effect knobs in the right panel, with BLEND last.
- Static source, parameter, geometry and ZIP checks passed. Windows compilation and in-host verification remain outstanding.

## 0.1.32 — VOCODER carrier and filter-bank controls — 25 November 2026

- Replaced CARRIER dropdown with amber radio LEDs and BANDS with a stepped rotary in a separate panel. Two compact rows contain sixteen rotary controls, with BLEND last.
- Added SHIFT, CONTOUR, COMPAND, MOD IN, CAR IN, HARMONIC and SUB. Added all eight new rotary targets (including BANDS) to the sequencer.
- Existing carrier note gating remains in place.

## 0.1.31 — VOCODER speech clarity and note gating — 25 November 2026

- Gate complete Saw/Pulse wet output, including NOISE and UNVOICED, with a latency-aligned MIDI note gate (5 ms attack, 35 ms release). Maintain output while any note is held; clear carrier filter state after gate closure. Noise carrier remains independent of MIDI; silent external carriers also suppress noise and consonant leakage.
- Add bounded adaptive carrier-band equalisation to Saw/Pulse and strengthen consonant preservation. New defaults: ATTACK 5 ms, RELEASE 45 ms, UNVOICED 65%; NOISE remains 0%. No new parameters or additional reported latency.
- Integrated standalone tests at 44.1, 48, 96 and 192 kHz passed all six band counts, parameter impact, neutral/bypass paths, finite extremes and exact no-note silence with NOISE and UNVOICED both at maximum. Targeted note-gate ASan/UBSan passed; speech renders were finite. Windows build, perceptual speech quality and CPU benchmarking remain unverified.

## 0.1.30 — VOCODER refinement — 25 November 2026

- Expand VOCODER to six band counts (8–48) and add BANDWIDTH (50–200%), DETUNE (0–100 ct, internal carriers) and UNVOICED (0–100%, high-frequency consonant preservation). All three parameters are saved, host-automatable and sequencer targets 90–92. Filter centre trigonometry is cached; bandwidth changes preserve filter state and have approximate overlap gain compensation.
- Use the shared centred nine-knob grid with BLEND last; move CARRIER and BANDS to upper left, remove the redundant VOCODER heading and disable DETUNE for Noise/Sidechain. Reuse existing tooltip and dropdown behaviour.
- Integrated standalone tests at 44.1, 48, 96 and 192 kHz passed for every band count, new controls, carrier modes, mono/stereo, MIDI release, exact neutral and missing-sidechain paths, and changing extreme parameters. ASan/UBSan passed. Speech test rendered Saw, Pulse and Noise without nonfinite values. Windows build, in-host audio/MIDI routing, listening and CPU measurements remain unverified.

## 0.1.29 — FREEZE radio selectors and HARMONY label — 25 November 2026

- Replace FREEZE MODE and DIRECTION dropdowns with independent mutually exclusive amber radio groups using HARMONY styling. Both groups share a separate left selector panel with a 6 px gap to the eight-knob panel. Remove the redundant FREEZE heading; preserve knob size and placement.
- Shorten all four HARMONY INTERVAL control captions to INT, including their information-strip help prefixes. Host parameter IDs, ranges, sequencer target names and all DSP remain unchanged.
- Static geometry, choice binding and source-diff checks passed; Windows build and in-host GUI verification remain outstanding.

## 0.1.28 — FREEZE usability and HARMONY readability — 25 November 2026

- Enlarge all HARMONY voice labels (9.5 to 11 px) and readouts (10 to 11.5 px); increase label and text-box heights without changing the rotary drawing area, voice/mode layout or LEDs.
- Replace FREEZE Live recording-only operation with a continuous rolling granular effect. Hold and MIDI wait for usable audio and trim initial/trailing near-silence instead of capturing startup silence. Reserve source-position room for phase alignment on short captures, keep rolling read positions valid on buffer wrap, and allow high DRIFT to decorrelate grains.
- Retain the MIDI capture between note releases; at full BLEND only held/releasing voices sound. Use a square-root velocity response and voice-count gain normalisation to improve level. Return to Live to acquire a new capture. No additional reported latency or migration code.
- Standalone tests passed at 44.1, 48, 96 and 192 kHz for Live octave shifting, Hold after silence, MIDI capture after silence and delayed input, note release/retrigger, chords and extreme settings including rolling-buffer wrap. ASan/UBSan passed. Integrated-chain tests on the supplied recording verified output changes for each grain control and direction in all three modes, and exact zero-BLEND Live passthrough. Windows build, GUI, physical MIDI routing, subjective listening and CPU benchmarking remain unverified.

## 0.1.27 — FREEZE refinement — 25 November 2026

- Change the four HARMONY voice power LEDs to the green HOST SYNC colour; retain amber mode selection. Reduce FIXED/SCALE/MIDI radio label font from 10.5 to 9 px, retaining the MODE heading.
- Add FREEZE density (2–8 overlapping grains), smoothing, source-position drift and adjustable 100–8000 ms capture. All eight rotary controls remain visible at full size, with BLEND last.
- Replace monophonic MIDI playback with eight velocity-sensitive voices sharing a preallocated recording buffer; add four sequencer targets. No additional reported latency or preset migration.

## 0.1.26 — HARMONY panels and FREQ layout — 25 November 2026

- Removed FREQ heading and centred SYNC above DELAY.
- Replaced HARMONY mode dropdown with mutually exclusive amber radio controls.
- Added four numbered voice power LEDs, saved and automatable, muting the corresponding voice through the existing fade path without changing its LEVEL parameter.
- Separated HARMONY into five panels with 6 px gaps and increased vertical space between knob rows.

## 0.1.25 — HARMONY refinement and FREQ sync — 25 November 2026

- Replace FREQ SYNC dropdown with a green LED using the sequencer HOST SYNC colour. DELAY displays either milliseconds or eight tempo divisions and retains separate settings; both are sequencer targets. Use identical centred PITCH/FREQ nine-knob grids.
- Add HARMONY Fixed, Scale and MIDI modes; independent per-voice FORMANT, HUMAN and DELAY controls. All 24 knobs visible in two compact rows per voice. Add 12 voice targets and one delay-division target. Shared input pitch detection runs only when required, including when TUNE is off. No extra reported latency; per-voice delay is intentional. Current state schema updated without migration.
- Standalone C++17 tests at 44.1, 48, 96 and 192 kHz passed for scale/MIDI targets, eight sync divisions, harmony pitch, pan, delay, formant, humanisation and muting. ASan/UBSan passed for these tests. Windows compilation, DAW GUI, MIDI/tempo routing, listening and measured CPU remain unverified.

## 0.1.24 — FREQ refinement and selector layout — 25 November 2026

- Place PITCH and FREQ operating selectors at the upper left, stack FREEZE, VOCODER and DE-ESS dropdowns at the left, and retain the existing left-side TUNE selectors. Keep full-size knobs and BLEND last among rotary controls. Preserve header, sequencer, tooltip styling and wheel handling. Update AGENTS.md.
- Add host-automatable FREQ SYNC (Free, straight/dotted/triplet note divisions), MOD RATE, MOD DEPTH, PHASE and FB LP; append four continuous sequencer targets. Tempo sync is independent of sequencer host sync. Preallocate six seconds of feedback history per channel; invalidate on disable instead of clearing the full buffer on the audio thread. Feedback remains capped at 95%. Report a feedback-dependent tail estimate of at least 15 seconds. No additional fixed latency or migration code.
- Standalone C++17 tests at 44.1, 48, 96 and 192 kHz cover sideband frequencies, modulation, stereo phase, filtering, feedback delay, 95% feedback transitions, mono and neutral chain. ASan/UBSan passed at all four sample rates. Static parameter/selector/geometry checks and ZIP integrity passed. Windows JUCE build, DAW appearance, host tempo integration and CPU measurements remain unverified.

## 0.1.23 — BLEND knob layout correction — 25 November 2026

- Restore the v0.1.21 FREQ, FREEZE, MORPH and VOCODER control positions. BLEND remains the last rotary knob, not necessarily the last control in the panel. PITCH retains its v0.1.22 layout and algorithms. Clarify AGENTS.md. No DSP or parameter changes.
- Static layout and source comparison passed; Windows build and DAW appearance remain unverified.

## 0.1.22 — PITCH algorithms and blend layout — 25 November 2026

- Add host-automatable ALGORITHM selection: Spectral (phase-locked), Vocal (detected-period-aligned time-domain grains with unvoiced passthrough and granular fallback), and Granular (waveform-aligned overlapping resampled grains). Selected modes also drive the manual feedback shifter. Fixed reported latency remains unchanged; no processing-time allocations added. Precomputed low-pass resampling filters reduce upward-resampling aliasing. FORMANT, PRESERVE and TRANSIENT remain Spectral-only; these controls are disabled in Vocal and Granular. GLIDE, DETUNE, BLEND and FEEDBACK remain available in every mode. TUNE-only and HARMONY use spectral processing.
- Move BLEND to the far right in PITCH, FREQ, FREEZE, MORPH and VOCODER. Retain full-size knobs and use the shared dropdown styling, wheel handling and tooltip resolution. Update AGENTS.md. No compatibility/migration code added.
- Standalone C++17 integrated tests passed at 44.1, 48, 96 and 192 kHz, including 36 steady-tone shift measurements, neutral fixed-delay passthrough, TUNE correction at zero/full PITCH blend, extreme combined shifts and 95% feedback with mode changes. ASan/UBSan completed successfully before a signature-only cleanup; final ordinary integrated tests passed. Processed the supplied 451,608-frame stereo recording at +7 st in all three modes; output differences measured. Windows JUCE build, DAW layout, listening and CPU usage remain unverified. Vocal naturalness, formants and mode-transition artifacts need listening evaluation.

## 0.1.21 — PITCH feedback range — 25 November 2026

- Raise PITCH FEEDBACK to 95% in both host parameter range and DSP clamp; retain the bounded feedback loop. No changes to BLEND or global MIX routing. Clarify that both must be 100% for shifted-only audio with PITCH alone.
- Omit the zoom reference GIF from this and future packages.
- Standalone C++17 integrated-chain tests passed at 44.1, 48, 96 and 192 kHz: 95% feedback with -24, 0, +12 and +24 st on a tone followed by silence; shifted-only frequency checks at +12 st with full PITCH BLEND. Windows build and DAW listening remain unverified.

## 0.1.20 — PITCH blend and feedback — 25 November 2026

- Add PITCH BLEND (0–100%, default 100%) and FEEDBACK (0–90%, default 0%); both are host-automatable and continuous sequencer targets. Nine full-size knobs fit on the existing panel.
- Use a latency-aligned correction-only reference when blending the transformed lead, and a separately gated, bounded spectral feedback loop that reapplies the manual interval only. No additional reported latency. Partial blend with active TUNE can require a second FFT; feedback can require a third. Unused FFTs sleep after fades. HARMONY remains independently controlled and follows configured lead intervals.
- Remove redundant neutral-expression TUNE correction recalculation; use the current expression path for all settings. No development-version migration code added.
- Standalone full-chain tests and ASan/UBSan passed at 44.1, 48, 96 and 192 kHz, including 0/50/100% blend, TUNE retention, cascaded frequencies, mono, disabled PITCH and parameter transitions at extreme settings. Processed the supplied 451,608-frame stereo recording at +12 st: 50% BLEND and 65% FEEDBACK each measurably change the output. Actual Windows JUCE build, DAW listening, GUI and CPU remain unverified. Dedicated vocal/granular algorithms remain separate development work.

## 0.1.19 — PITCH cleanup and glide — 25 November 2026

- Remove Classic bin-remapping, the single-purpose algorithm selector and earlier development preset migration code. TUNE, PITCH and HARMONY use phase-locked spectral processing. Current state schema 3.
- GLIDE now smooths manual pitch changes in musical pitch units, including the return to zero. At the selected duration the transition is approximately 99% complete. TRANSIENT remains spectral-flux-triggered phase reseeding; it is not a separate audible effect at neutral pitch.
- AGENTS.md specifies no legacy migration or redundant DSP solely for unreleased development compatibility.
- Tested the supplied 48 kHz stereo recording (451,608 frames) with phase-locked pitch at +12 st, TRANSIENT endpoints, neutral passthrough and manual GLIDE transitions. Standalone full-chain finite-output tests at 44.1, 48, 96 and 192 kHz and targeted ASan/UBSan tests passed. Windows/DAW build and perceptual improvement remain unverified.

## 0.1.18 — PITCH refinement, part 1 — 25 November 2026

- Add PRESERVE (0–100%), GLIDE (0–500 ms), DETUNE (0–100 ct), TRANSIENT (0–100%) and ALGORITHM (Classic / Phase-locked). All default to the previous processing. Seven full-size knobs and one dropdown fit on the existing PITCH panel. Four new continuous targets are appended at 63–66; ALGORITHM is a host-automatable choice. Saved parameter values and earlier target IDs remain unchanged. Normalised host automation of target selectors may need adjustment.
- Apply approximate envelope compensation against combined lead transposition, optional manual glide, symmetric stereo detune and onset-dependent spectral phase reseeding. Optional peak-region translation reuses the existing harmony renderer in the lead engine without modifying the harmony settings or DSP path. No additional FFT stage, reported latency or realtime allocation. New controls are scoped to PITCH; Classic remains the default. Large Classic shifts can attenuate substantially. Phase-locked is an alternative, not a dedicated vocal or granular algorithm; mode changes may cause a phase-transition artifact. Independent PITCH BLEND, FEEDBACK and dedicated vocal/granular algorithms remain for later work.
- Standalone C++17 tests at 44.1, 48, 96 and 192 kHz: 4,561,200 exact previous-engine sample comparisons, 9,122,400 finite-output checks across frequency and transition tests, 16 control-impact checks (1,520,400 finite samples, also passed ASan/UBSan), and 1,013,600 integrated-chain comparisons with PITCH disabled and TUNE active. Tested phase-locked stereo shifts retain substantially more consistent levels on the steady tones; real vocals, complex material, actual CPU use, Windows JUCE compilation and DAW GUI remain unverified.

## 0.1.17 — TUNE refinement — 25 November 2026

- Add TOLERANCE (0–100 ct), VIBRATO (0–100%) and REFERENCE (400–480 Hz, default 440 Hz), with neutral defaults and appended sequencer choices 60–62. Add Custom and MIDI at the end of the existing SCALE list. Twelve independently saved and automatable absolute pitch-class buttons; an empty custom scale disables correction. MIDI targets the nearest held note within two octaves, with channel-specific note tracking and note-off/all-notes-off handling. No held eligible note means no correction. MIDI is shared with existing MIDI modules.
- VIBRATO blends instantaneous pitch error with an approximately 180 ms smoothed error, reset on target changes. TOLERANCE applies a continuous deadband. The tuner displays the actual selected DSP target and active reference. All five rotary controls retain their original dimensions; the tuner display is smaller to make room for them and the custom note row. Shared dropdowns, units and help handling retained. No in-panel help captions.
- Extend only the shared spectral correction limit to ±24 st for MIDI; existing nine scales retain their previous quantisation arithmetic at neutral settings. Existing PITCH, HARMONY and remaining module algorithms are otherwise unchanged. No additional reported latency. At extreme upward shifts, the existing spectral engine may substantially attenuate the signal. Vibrato preservation is approximate, not a dedicated vocal model.
- Standalone C++17 tests: 324,000 exact original quantisation comparisons; 20,480 custom-mask checks and six reference checks; MIDI and expression tests; 3,420,900 exact previous-engine audio comparisons and 7,982,100 finite samples across four sample rates. Targeted ASan/UBSan integrated chain smoke test passed 768,000 finite samples; the longer sanitizer run did not complete within the tool time limit. Windows JUCE build, DAW MIDI routing, GUI rendering, listening and actual CPU usage remain unverified. Expanded SCALE and sequencer target lists can affect existing normalized host automation; saved parameter values and prior target IDs remain unchanged.

## 0.1.16 — Value units and stronger compression — 25 November 2026

- Use the existing parameter metadata for every main-panel dial readout after creating its slider attachment. Display st, ct, Hz, ms, dB and %, with interval-appropriate precision and numeric entry support. Widen only FREQ SHIFT/OFFSET slider bounds and value boxes to fit signed fractional Hz values; knob centres remain unchanged. Sequencer formatting is retained.
- Strengthen CHANNEL COMP: fixed -42 dB threshold, 8:1 full-strength ratio, 3 ms gain attack, 100 ms release, and up to 4 dB automatic makeup. Existing COMP values above zero intentionally sound different; zero COMP, other CHANNEL controls, parameter IDs and ranges are preserved.
- Standalone C++17 ASan/UBSan tests at 44.1, 48, 96 and 192 kHz passed 4,561,200 exact zero-COMP/bypass comparisons and 26,698,224 finite-output checks. Full compression reduced a -24 dBFS peak steady tone by approximately 11.2 dB versus no reduction in v0.1.15. Windows JUCE build, GUI suffix rendering, actual listening and CPU measurements remain unverified.

## 0.1.15 — Parameter ranges and editor persistence — 25 November 2026

- Retain the selected module per processor instance across editor recreation, with optional host-state restoration independent of sound presets.
- Expand PITCH and FORMANT to ±24 st, including the shared lead/harmony DSP limits. FINE displays cents. Expand FREEZE SIZE to 500 ms with 2.1-second prepared capacity, retaining the original snapshot length where sufficient.
- Expand FREQ FEEDBACK to 95% with the existing bounded recirculation; report a 15-second host tail. Expand CHANNEL LOW, MID, HIGH and PRESENCE to ±24 dB, with neutral detents.
- Fit the entire drag marker and caption inside the available label width and widen the MORPH HARMONICS and DE-ESS THRESHOLD labels.
- Existing parameter IDs, preset values and sequencer target order retained. Normalised host automation and sequencer modulation depths for expanded ranges may change.
- Standalone endpoint checks and ASan/UBSan passed at 44.1, 48, 96 and 192 kHz. Original-range chain hashes matched v0.1.14 across 3,040,800 stereo samples (including freeze capture). Windows compilation, PHI editor lifecycle and GUI rendering remain unverified.

## 0.1.14 — Channel strip and dropdown scrolling — 25 November 2026

- Added CHANNEL with seven neutral-by-default saved and automatable parameters: GATE, COMP, LOW CUT, LOW, MID, HIGH and PRESENCE. Appended sequencer choices 53–59. Stereo-linked dynamics, complementary tonal bands and a short enable/disable fade; no new latency or audio-thread allocations.
- Corrected C4244 in TransformVocoder.h by using float zero for both delay-buffer fills. No change to vocoder arithmetic.
- Shared stepped dropdown implementation for all twelve choices; discrete wheel events move exactly one item, guard against duplicate internal-label callback, ignore inertial scrolling and accumulate smooth gestures. Retained existing styles and tooltip ownership. Waveform commands retain wheel position after resetting their display. User sequence refresh retains a matching selection.
- Standalone C++17 tests at 44.1, 48, 96 and 192 kHz: identical output hash over 1,520,400 previous-chain samples; 760,200 exact neutral samples; 28 control-impact tests; 7,418,552 finite samples; ASan/UBSan passed. Mock wheel handler tests passed. Windows JUCE build, real mouse-wheel behaviour, DAW listening and measured CPU remain unverified. Normalised sequencer target-selector automation may require adjustment.

## 0.1.13 — De-esser — 25 November 2026

- Added stereo-linked frequency-selective de-essing, split-band/broadband modes and removed-signal monitoring. Five continuous controls append sequencer targets 48–52; RANGE defaults to zero for neutral compatibility.
- Module tabs and their LEDs share identical function descriptions; removed persistent instructional/status text from module panels. Retained parameter labels, main help strip and tuner measurements. Updated AGENTS.md.
- Standalone C++17 tests passed 1,216,320 exact neutral comparisons against v0.1.12 with PITCH active, 4,713,240 finite sample checks, four sample rates (44.1, 48, 96 and 192 kHz), split-band and broadband attenuation, removed monitoring, threshold, stereo equality, settled bypass and AddressSanitizer/UndefinedBehaviorSanitizer.
- Windows JUCE compilation, DAW hover behaviour, listening and actual CPU usage remain unverified.

## 0.1.12 — Multiband Vocoder — 24 November 2026

- Added VOCODER with 12/24 bands, eight-voice MIDI saw/pulse synthesis, noise and optional mono/stereo external sidechain carrier, plus ATTACK, RELEASE, FORMANT, WIDTH, NOISE and BLEND. Six continuous controls append sequencer choices 42–47; both dropdowns reuse the shared tooltip and wheel-enabled styling. BLEND defaults to zero for existing schema-2 presets.
- Dedicated logarithmic filter bank with separate modulator/carrier filters and stereo envelopes, smoothed formant displacement, wet width, noise and blend. Both carrier paths align to the existing spectral delay, without additional reported latency or audio-thread allocation. Processing sleeps at zero blend or after disable fade. Optional sidechain uses a separate bus view and main-output-only writes; MIDI events are shared with FREEZE and the sequencer without consumption.
- Standalone C++17 tests at 44.1, 48, 96 and 192 kHz passed 2,090,542 exact comparisons, 14,732,176 finite output checks, 60 feature checks and 380,100 mono equality checks. AddressSanitizer and UndefinedBehaviorSanitizer passed. Existing DSP engine headers are unchanged.
- Windows JUCE compilation, DAW sidechain/MIDI routing, live tooltip behaviour, listening and actual CPU measurements remain unverified. Sidechain needs host routing; carrier/band changes can reset state. No sustain pedal, pitch bend or MPE yet. Normalised sequencer target-selector automation may need adjustment after appended choices.

## 0.1.11 — Harmonic Morph — 24 November 2026

- Added MORPH pitch-following harmonic resynthesis after FREEZE and before VOCODER, with HARMONICS, TIMBRE, SUB, RESPONSE and BLEND. All five saved, host-automatable controls append sequencer choices 37–41. BLEND defaults to zero, including earlier schema-2 presets.
- Reuses the YIN detector implementation on the post-FREEZE signal, generating a phase-continuous fundamental, harmonics 2–6 and optional sub-octave. Separate stereo amplitude envelopes, smoothed harmonic weights, bounded wet fade and Nyquist guard. No audio-thread allocations, additional FFT or reported latency. Zero-BLEND/disabled processing sleeps after the 20 ms wet fade.
- Standalone C++17 tests at 44.1, 48, 96 and 192 kHz passed 3,040,792 exact comparisons (previous chain, zero blend, settled disable, silence and tested noise), 32 frequency/harmonic balance checks including upstream PITCH transposition, 20 control-impact checks and 13,303,500 finite sample checks. AddressSanitizer and UndefinedBehaviorSanitizer passed.
- Existing engine headers, corrected tooltip resolver and GUI layouts are unchanged. Monophonic tracking is approximate and adds response time, not latency. Stereo resynthesis shares oscillator phase; chords and complex audio are not reliable tracking inputs. Windows build, DAW integration, listening quality and actual CPU measurements remain unverified. Existing normalized target-selector automation may need adjustment.

## 0.1.10 — Granular Freeze — 24 November 2026

- Added FREEZE with Live (rolling history), Hold (sustained capture) and MIDI (held-note capture with last-note priority), PITCH ±24 st, SIZE 20–250 ms, POSITION 0–100%, BLEND 0–100% and Forward/Reverse DIRECTION. All six parameters are saved and automatable; the four rotary controls append sequencer choices 33–36. Earlier schema-2 presets retain neutral defaults. The audio snapshot is transient, not preset data.
- Added an independent, preallocated two-second stereo capture engine after HARMONY and before FREQ. Two overlapping grains use complementary smoothstep windows, interpolated reads and a local waveform alignment search. No extra FFT or reported latency; sample-position MIDI input is shared without consuming the existing sequencer events. Module release fades over 15 ms, then disabled processing stops. No audio-thread allocation. Fully muted playback suspends grain reads while retaining the snapshot.
- Reused the existing tooltip owner resolver, identical heading/control descriptions and wheel-enabled dropdown styling for both choices. Existing tooltip logic and all prior DSP engines remain unchanged.
- Standalone C++17 tests at 44.1, 48, 96 and 192 kHz passed 20,905,500 exact sample comparisons (live/disabled paths and previous-chain comparisons), 88 expected-frequency presence checks, 11,757,800 finite sample checks, mono/stereo capture, forward/reverse, MIDI priority/release and position/blend tests. AddressSanitizer/UndefinedBehaviorSanitizer passed. These tests are not a Windows JUCE build or a DAW integration test.
- Fixed grain overlap may colour complex material, and upward interpolation is not bandlimited. The host tail estimate remains eight seconds even though Hold can sustain while the host processes audio. DAW MIDI routing, GUI hover behaviour, listening quality, Windows compilation and actual CPU usage remain unverified. Existing normalized host automation of sequencer target selectors may require adjustment after adding choices.

## 0.1.9 — Tooltip Ownership Fix — 24 November 2026

- Centralised hover help resolution for the main interface and sequencer. The owning ComboBox or Slider now takes precedence over internal child labels, preventing plugin-name or selected-item prefixes. Label and control share the same parameter name and description, including SIDEBAND, KEY, SCALE and DIRECTION. Unnamed standalone help no longer receives an invented title.
- Added an explicit cross-project tooltip ownership and verification rule to AGENTS.md. No DSP, parameter, preset, sequence, control layout or Resources changes. Windows build and in-DAW hover verification remain required.

## 0.1.8 — Frequency Shifting — 24 November 2026

- Added FREQ SHIFT (±2000 Hz), OFFSET (±1000 Hz stereo separation), FEEDBACK (0–80%), DELAY (1–100 ms), BLEND (0–100%) and SIDEBAND (Upper, Lower, Ring). All six are saved and host-automatable; the five continuous controls append sequencer choices 28–32. The dropdown matches the existing wheel-enabled choices. Earlier schema-2 presets remain neutral.
- Added an independent quadrature allpass single-sideband engine and ring modulation, with a bounded fractional-delay feedback loop, cached oscillator rotation, parameter smoothing and short bypass fades. No extra fixed latency, FFT, allocation during processing or dependency. Disabled/neutral FREQ stops processing after the fade. The host tail estimate is now eight seconds for feedback.
- Standalone C++17 tests at 44.1, 48, 96 and 192 kHz passed 3,329,568 exact comparisons (previous-chain and settled bypass), 192 frequency/feedback amplitude measurements, and 21,057,540 finite sample checks. ASan/UBSan passed.
- Existing TUNE/PITCH/HARMONY DSP, layout, master, and sequencer controls are unchanged. Existing normalized host automation of target selectors may require adjustment. Near-DC/Nyquist sideband performance, listening, Windows compilation, DAW integration and actual CPU usage remain unverified.

## 0.1.7 — Harmony Voices — 24 November 2026

- Added four independently adjustable interval voices with simultaneous INTERVAL, PAN and LEVEL controls, fixed relative intervals of ±24 semitones and neutral default levels.
- Added parallel spectral harmony processing with peak-region phase locking, aligned to the existing lead latency and following TUNE/PITCH offsets. Only audible or fading voices process audio; gain and stereo balance are smoothed. The established lead DSP is unchanged.
- Appended twelve host-automatable parameters and sequencer target choices 16–27; the existing 32 steps and 16 target slots remain intact. Older schema-2 states restore muted harmony defaults.
- Standalone C++17 tests passed 4,865,280 exact-value comparisons against v0.1.6 with harmony inactive, 40 expected-frequency presence checks with mono/stereo and combined lead offsets, unison/level/pan and fade-out checks, and 3,040,800 finite output comparisons at 44.1/48/96/192 kHz. ASan/UBSan passed.
- Windows VST3 build, actual DAW automation, GUI appearance, listening quality and CPU measurements remain unverified. Scale-aware/MIDI harmony, independent voice formants and humanisation are later stages.

## 0.1.6 — Formant Shifting — 24 November 2026

- Matched TUNE KEY and SCALE dropdown colours, centred text, compact font and mouse-wheel behaviour to the sequencer choices.
- Added PITCH FORMANT (±12 semitones, default 0), a saved and host-automatable parameter with sequencer target 15 appended. Existing target indices and state schema are retained; earlier presets default to zero. Normalized automation of target selectors may need adjustment.
- Independent relative spectral-envelope warping reuses the shared FFT, with preallocated power smoothing, bounded gain and frame-rate interpolation. No added latency, FFT or dependency; neutral FORMANT skips the envelope work and retains the previous engine.
- Standalone tests passed 6,081,600 exact comparisons against v0.1.5 at neutral FORMANT, 12 synthetic vowel envelope measurements, 24 steady-tone pitch tests, 7,602,000 finite output checks and ASan/UBSan.
- Formant processing is approximate; automatic formant preservation and low-latency vocal processing remain future work. Windows build, DAW listening and CPU measurement are unverified.

## 0.1.5 — Scale-based Pitch Correction — 24 November 2026

- Added TUNE KEY (12 roots), SCALE (9 scales), AMOUNT (0–100%, default 0%) and SPEED (0–200 ms, default 40 ms). The original input tuner and nearest permitted target note remain visible alongside these controls.
- TUNE and PITCH share one spectral engine and the existing fixed reported latency. Independent frame-rate correction smoothing is combined with the manual transposition ratio. Unvoiced input releases correction and disabling TUNE stops detection; FFT processing idles when neither stage requires it.
- Four new saved, host-automatable parameters; AMOUNT and SPEED append sequencer targets 13 and 14. Old preset defaults remain neutral, and all earlier target indices are retained. Normalized host automation of target selectors may require adjustment.
- Monophonic correction uses the existing input detector, with causal per-sample updates only when correction is active. Tuner-only analysis retains block processing. No new dependencies or audio-thread allocations.
- Standalone scale selection, previous-engine exact-output comparisons and detector-to-chain steady-tone tests passed. The shared spectral algorithm is an initial implementation; real vocals, transitions, formants, CPU and Windows/DAW integration require further validation. No additional fixed latency is introduced.

## 0.1.4 — Spectral Pitch Shifting — 24 November 2026

- Changed only the module power LEDs to aqua (#34d6c6), with 9 px diameter instead of 12 px; retained the 18 px hit areas and selected/unselected tab styling.
- Added PITCH (-12 to +12 semitones) and FINE (-100 to +100 cents), saved and host-automatable, with sequencer targets 11 and 12 appended.
- Added a self-contained streaming FFT phase vocoder with preallocated stereo/mono state, overlap-add and control transitions. The neutral and disabled paths preserve samples after the fixed, reported latency. FFT processing stops once disabled or neutral and its fade finishes.
- Added aligned dry, wet and host-bypass delay paths; frame latency is fixed at preparation (2048 samples at 44.1/48 kHz). Live monitoring therefore incurs latency even with PITCH disabled.
- Preserved schema-2 state and old target indices; missing pitch parameters default to zero. Existing normalized host automation of sequencer target selectors may need adjustment.
- TUNE detector, sequencer visuals, original header, MIX/OUT and Resources unchanged. Independent formants, correction and natural vocal/transient processing remain future work.
- Standalone frequency, exact delayed-neutral, finite transition and ASan/UBSan tests passed. Windows VST3 compilation, DAW integration, listening and real CPU use are unverified.

## 0.1.3 — Chromatic Tuner — 24 November 2026

- Restored grey fill, border and text on unselected tabs; retained the selected gold state and independently clickable amber power LEDs.
- Added a bounded, decimated YIN-style monophonic pitch detector with fractional-period interpolation, silence rejection and louder-channel stereo analysis.
- Added the TUNE note, frequency and cents display, fixed A4 = 440 Hz, with idle/bypass status. Analysis runs only while TUNE and master Power are enabled.
- Input analysis does not modify audio, add latency or create audio-thread allocations. No correction DSP or new saved parameters; preset schema, sequencer and master controls unchanged.
- Standalone detector tests passed; full Windows build and DAW testing remain required.

## 0.1.2 — Module Tab Styling — 24 November 2026

- Combined all nine tabs into one horizontal panel, retaining six-pixel panel gaps.
- Widened the buttons and embedded each independently clickable amber power LED within its tab. Selected tabs use a dark gold fill and gold outline; unselected tabs use muted gold.
- Renamed the local zoom constrainer variable to avoid MSVC warning C4458.
- No DSP, parameter IDs, preset schema, sequencer or other interface changes.

## 0.1.1 — Module Interface — 24 November 2026

- Added nine independent module tabs and amber enable LEDs, with saved/automatable power parameters and a contextual editor.
- Removed placeholder filter and distortion parameters, controls, DSP and build references.
- Added a provisional serial module chain with intentionally transparent module stages. Preserved master mix, gain, bypass, gate and sequencer processing; removed the obsolete DIST target only.
- Preserved header controls other than the obsolete DIST selector, retained the randomise button (disabled pending effect controls), existing MIX/OUT panel, sequencer appearance, zoom and data folder. Main panels use six-pixel gaps.
- Increased state schema to 2 because the temporary v0.1.0 parameter layout is no longer valid. Existing user sequence files remain compatible.
- Module audio algorithms, sidechain, actual Windows build and DAW validation are pending.

## 0.1.0 — Independent Project Foundation — 24 November 2026

- Forked the successfully built Dusk v0.1.2 reusable template without changing audio algorithms or interface geometry.
- Assigned product name Transform, manufacturer code `sl23`, plugin code `trf1`, bundle ID `com.sl23.transform`, and general Fx category.
- Renamed processor/editor classes, sequencer namespace and source files; updated build paths and target names.
- Started independent `TransformParameters` schema 1, `TransformSequence` XML, `.transformpreset` and `.transformseq` extensions, and drag prefix.
- Runtime data folder resolves to `Transform_Data`; build creates only the portable binary. Resources excluded.
- Pitch and voice modules are not implemented in this identity-only checkpoint. Windows compilation and host validation remain required.

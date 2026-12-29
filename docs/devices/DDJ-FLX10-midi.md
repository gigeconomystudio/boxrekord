# DDJ-FLX10: controls and MIDI signals

What the DDJ-FLX10 sent to Linux on 2026-12-29 while rekordbox was open and connected to it.

**Not finished yet.** All 150 controls on decks 1 and 2 and the mixer arrived. Of the pads, 64 of 128 arrived;
the others have not been pressed yet. That does not mean they are broken.

It shows that a signal reaches Linux, not that rekordbox reacts to it.

| Tested with | |
|---|---|
| Controller | DDJ-FLX10, USB 2b73:0041, firmware 0114 |
| Computer | MacBook Air (M1), Arch Linux ARM, kernel 7.3.0 |
| rekordbox | 7.3.0 |
| Proton | GE-Proton11-20, local ARM64 build of 2026-12-26 (older than the GE-Proton11-20-r2 release) |

## Reading the codes

Codes are hexadecimal: first the status byte, then the number. `900B` is a note on channel 1, number `0B`.

- **Deck:** the last digit of the status byte is the deck, counted from 0. PLAY is `900B` on deck 1, `910B` on
  deck 2, `920B` on deck 3 and `930B` on deck 4. The tables below write this as `9n0B`.
- **Buttons** send 127 when pressed and 0 when released. Selectors and switches send 127 for the new position
  and 0 for the old one, so a position without a release is normal.
- **Knobs and faders** send two messages: the coarse value, and the fine value on the number plus `20`.
  Volume fader 1 is `B013` and `B033`.

## Checked at the controller

| What | Result |
|---|---|
| PLAY starts a track | yes, on decks 1 and 2 |
| CUE light | yes, on decks 1 and 2. PLAY and CUE stay dark while no track is loaded. |
| PLAY light | yes; it blinks while a track is paused |
| Browse knobs | yes: turning moves through the track list, pressing loads the track on that side |
| Volume faders and crossfader change the sound | yes |
| Headphones and headphone CUE | yes, with the FLX10 picked as rekordbox's audio device |
| Level meters on the controller | not checked yet |
| Jog screens | yes, on deck 1: waveform and track time move as they should. The other decks are not checked yet. The screens first need a start-up message that boxrekord does not send yet; without it they say "No audio driver". |
| Needle on the jog screens ("Digital Marker") | hidden by default; pressing SHIFT twice shows it, on deck 1 |

## Decks

| Control | Code | Deck 1 | Deck 2 |
|---|---|---|---|
| PLAY/PAUSE | `9n0B` | arrived | arrived |
| CUE | `9n0C` | arrived | arrived |
| Jog wheel, touch | `9n36` | arrived | arrived |
| Jog wheel, top (scratch) | `Bn22` | arrived | arrived |
| Jog wheel, side (pitch bend) | `Bn21` | arrived | arrived |
| Tempo slider | `Bn00` | full range | full range |
| Tempo reset | `9n41` | arrived | arrived |
| BEAT SYNC | `9n58` | arrived | arrived |
| KEY SYNC | `9n65` | arrived | arrived |
| QUANTIZE | `9n35` | arrived | arrived |
| SLIP | `9n40` | arrived | arrived |
| Slip reverse | `9n15` | arrived | arrived |
| Beat jump, back and forward | `9n5E` `9n5F` | arrived | arrived |
| Loop in | `9n10` | arrived | arrived |
| Loop out | `9n11` | arrived | arrived |
| 4-beat loop | `9n14` | arrived | arrived |
| Memory cue, back and forward | `9n51` `9n53` | arrived | arrived |
| Mix point, back and forward | `9n59` `9n5A` | arrived | arrived |
| Mix point link | `9n4A` | arrived | arrived |
| Stems: DRUMS, VOCAL, INST | `9n0D` `9n0E` `9n0F` | arrived | arrived |
| Stems with SHIFT, pressed twice | `9624` to `962F` | not confirmed | not confirmed |
| SHIFT | `9n3F` | arrived | arrived |

The stem buttons with SHIFT need two quick presses ("Part Instant Doubles" in the owner's manual): they copy
the other deck's track and play only that part. Single presses sent nothing. Two quick presses have not been
tried yet.

LOAD (pressing the browse knob on that side) is `9646` for deck 1, `9647` for deck 2, `9648` for deck 3 and `9649` for deck 4. Decks 1 to 3 arrived.

**Decks 3 and 4:** `9272` switches the left side to deck 3 and `9372` the right side to deck 4. Both arrived. After
switching, that side's buttons use the new deck's codes, so switch back before testing deck 1 or 2. The
other deck 3 and 4 buttons have not been pressed yet.

## Pads

A pad's code is `97` on deck 1, `99` on deck 2, `9B` on deck 3 and `9D` on deck 4, plus 1 while SHIFT is held. The
number is (mode - 1) x 16 + (pad - 1). The second page of a mode adds 8. For example, pad 3 in PAD FX 1 on
deck 2 is `9912`.

| Mode | How to reach it | Numbers | Deck 1 | Deck 2 |
|---|---|---|---|---|
| 1 HOT CUE | HOT CUE | `00` to `07` | arrived | arrived |
| 2 PAD FX 1 | PAD FX 1 | `10` to `17` | arrived | arrived |
| 3 BEAT JUMP | BEAT JUMP | `20` to `27` | arrived | arrived |
| 4 SAMPLER | SAMPLER | `30` to `37` | arrived | arrived, on the second page (`38` to `3F`) |
| 5 KEYBOARD | SHIFT + HOT CUE | `40` to `47` | not pressed yet | not pressed yet |
| 6 PAD FX 2 | SHIFT + PAD FX 1 | `50` to `57` | not pressed yet | not pressed yet |
| 7 BEAT LOOP | SHIFT + BEAT JUMP | `60` to `67` | not pressed yet | only with SHIFT held |
| 8 KEY SHIFT | SHIFT + SAMPLER | `70` to `77` | only with SHIFT held | not pressed yet |

For modes 5 to 8, hold SHIFT, press the mode button, let go of SHIFT, then press the pads.

The page buttons are `9n24` to `9n2B` (left) and `9n2C` to `9n33` (right), one pair for each mode.

## Mixer

| Control | Code | Channel 1 | Channel 2 | Channel 3 | Channel 4 |
|---|---|---|---|---|---|
| Volume fader | `Bn13` | full range | full range | full range | full range |
| TRIM | `Bn04` | full range | full range | full range | full range |
| HI | `Bn07` | full range | full range | full range | full range |
| MID | `Bn0B` | full range | full range | full range | full range |
| LOW | `Bn0F` | full range | full range | full range | full range |
| Sound Color FX knob | `B617` to `B61A` | full range | full range | full range | full range |
| Headphone CUE | `9n54` | arrived | arrived | arrived | arrived, see below |
| Crossfader assign A, THRU, B | `9n16` `9n1D` `9n18` | arrived | arrived | arrived | arrived |
| Input switch, 3 positions | `9n55` to `9n57` | 2 of 3 arrived | 2 of 3 arrived | arrived | 2 of 3 arrived |

**Check the input switches first.** Set each channel to the USB port your computer is on. With channel 4 on
USB B and the computer on USB A, headphone CUE 4 sent nothing, while the channel's fader and knobs still
did. With channel 4 on USB A it arrives, with rekordbox connected too.

**SHIFT + headphone CUE** (`9n39`) switches that channel's EQ knobs to stem volumes, and they then send other
codes. Press it again to go back.

| Control | Code | Result |
|---|---|---|
| Crossfader | `B61F` | full range |
| MASTER LEVEL | `B608` | full range |
| BOOTH LEVEL | `B609` | full range |
| Master CUE | `9663` | arrived |
| Headphones mix, level | `B60C` `B60D` | full range |
| Sampler volume | `B603` | full range |
| Mic EQ, high and low | `B607` `B60F` | full range |
| Mic switch: OFF, ON, TALK OVER | `966A` `966B` `966C` | arrived |
| LINE/PHONO, channels 3 and 4 | `9246` `9346` | arrived |

## Effects and browsing

| Control | Code | Result |
|---|---|---|
| Sound Color FX, 6 buttons | `9600` to `9605` | arrived |
| Sound Color FX part: VOCAL, DRUMS, INST | `961B` `961C` `961D` | arrived |
| The same with SHIFT | `961E` `961F` `9620` | arrived |
| Beat FX type, 14 positions | `9420` to `942D` | arrived |
| Beat FX channel, 7 positions | `9410` to `9416` | arrived |
| Beat FX beat, down and up | `944A` `944B` | arrived |
| Beat FX level | `B402` | full range |
| Beat FX ON | `9446` | arrived; it sends 127 for on and 0 for off. With SHIFT: `9443`. |
| Browse knob | `B640` | arrived |
| BACK | `9665` | arrived |
| VIEW | `967A` | arrived |

## Signals we can't explain yet

| Code | What we saw | Our guess |
|---|---|---|
| `9460` | changes when the Beat FX channel selector stops | none |
| `B430` to `B43D` | 14 fixed values, sent when the Beat FX channel selector stops | one stored setting for each Beat FX type |
| `B450` `B470` | always 9 and 48, which makes 1200 | the Beat FX tempo, 120.0 BPM |

## Still open

- **Unplugging the controller:** after a replug, Linux sees everything again, but rekordbox does not reopen the
  controller's MIDI, so its buttons do nothing in rekordbox. Restarting rekordbox helps.
- With deck 4 selected, rekordbox showed "AUDIO UNAVAILABLE" on it. Channel 4 was on USB B at the time, which
  may be why.
- To add the missing controls, see [testing a controller](../testing-controllers.md).

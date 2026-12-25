# Testing a controller

Got a DJ controller that isn't in [the table](devices.md)? One command tests it and writes a report:

    bin/rekordbox-decktest

Before you start: install rekordbox with boxrekord, close it, plug the controller in, and turn your
speakers down. You need `alsa-utils`, and `gh` if you want to send the report from the command line.

| Step | What it does | What you do |
|---|---|---|
| detect | Looks for the sound card, MIDI port, HID access and rekordbox's own mapping file | nothing |
| audio | Plays a quiet one-second tone on each output and checks that it takes the right time | nothing |
| connect | Starts rekordbox and checks that it opens the controller and sends to it | nothing |
| controls | Ticks off each control as its message arrives | move and press everything, in any order |

The controls step ends by itself 45 seconds after the last new control. You can run one step at a time,
for example `bin/rekordbox-decktest controls`; the results are added to the same report.

## What it can't check

It can't see or hear. A pass does not mean that lights, level meters, jog wheel screens or sound quality
are right. It also shows that a control *reaches Linux*, not that rekordbox reacts to it. Please say in
the pull request if something looked or sounded wrong.

## Sending the report

    bin/rekordbox-decktest submit

This shows the report, asks first, then opens a pull request from your GitHub account. The report holds the
controller's name, USB id and firmware version, your kernel and rekordbox versions, and the results. It has
no serial number and no user name.

After adding or changing a report by hand, run `tools/device-reports` to update the table.

## Safety

The tool never sends MIDI to the controller and never touches its firmware. rekordbox itself may offer a
firmware update: don't install one through Wine, because a failed update can make a controller unusable.

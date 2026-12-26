# Der Clou! Open Source Project
[![ko-fi](https://ko-fi.com/img/githubbutton_sm.svg)](https://ko-fi.com/W7W8M9SU8)

Based on V0.8 (2019-11-26) of http://sourceforge.net/projects/cosp

## Genesis / Mega Drive

See [what changes from the German Profi desktop game](genesis/DIFFERENCES.md)
for gameplay differences, missing features, cartridge shortcuts and test results.

Build the German cartridge from the repository root with Python 3.9+ and
Docker:

```sh
./build-genesis.sh
```

Open `build/genesis/DerClou.bin` with a **six-button pad in port 1**.
Choose **MD Joypad 6 Button** in Genesis Plus GX or **gamepad6.1** in
BlastEm. If the German controller prompt appears, select the six-button
device and release all buttons. See [Mac keys](tools/genesis/macos/README.md).
On Apple Silicon with Command Line Tools, `./Play\ Genesis.command`
packages the existing ROM and opens it locally. Rebuild after source changes.
Use `./Play\ Genesis.command --check` to verify the app signature, boot the
bundled ROM and test keyboard, video, audio samples and password entry without
opening a window. Both modes require the pinned Genesis Plus GX core; the
launcher tries Libretro's nightly download if the local copy is missing.

Choose **Neues Spiel starten** for the campaign or **Intro ansehen** to
replay the intro. Reach the kiosk by accepting Briggs's offer. In the
hotel room, **C** waits an hour. Press **B** for the hotel menu, then
**C** to see your password. Use **Left/Right** to read all pages and
**A** to close. At the title press **C** to enter it, **A** to type,
**B** to erase and **Start** to submit. You can keep one draft until
you commit, discard it or turn off the console.

New [passwords](genesis/PASSWORDS.md) save everyone's location (V3),
changed vehicles (V4), learned skills (V5), police recognition and
vehicle suspicion (V6), and the order Matt met people (V7). Versions
1 and 2 still load, with people at their starting
positions for that checkpoint. The next password screen shows an upgraded
code. Keep the original if you still play an older ROM.

<details>
<summary>Optional previews (spoilers)</summary>

Starting at the title, press **C → A ← A ↑** three times. Release each
button before pressing the next. The first C opens the password screen;
finish the sequence there. The title returns with **← Pläne** and
**→ Extras** available until power-off. The extras include a radio
exercise, an example plan and an ending preview.

</details>

The German Profi cartridge uses subtitles and dialogue panels for speech.
Music and effects play on the console. **A**, **B** or **Start** skips
the intro. At Victoria Station, **A** or **Start** advances a page and
**B** goes back. Enter London, walk to **Holland Street** and choose the
**Ugley Dog Hotel**. Claim a reservation under **Mark Goldberg**. After
the call home, return to Holland Street and enter **Fat Man's** to meet
Briggs. **B** lets you reconsider a highlighted answer. **A** or **Start**
confirms it for the rest of the game.

If you accept, read both records and Matt's comment. Walk back through
Holland Street and reception to your room. After the letter and credits,
press **B** for the hotel menu. **C** shows a password here, even before
the first burglary. Briggs gives you a Fiat and the kiosk plans.

To prepare, choose **London erkunden**. Go back to Fat Man's, press **Y**
and offer Justin White a **Job** for two. Accept the share. Take a taxi
from Holland Street to Watling Street and buy a £6 **Brecheisen** from
Mary. Return to your room via Holland Street. Press **B**, select
**Objekt planen** and choose the kiosk. Under **Fahrer** choose Justin,
then press **Start**. You can hire another qualified driver or trade the
Fiat. The kiosk selects your only car automatically. For later London
jobs or if you own several cars, choose one under **Fluchtwagen**.

On a purchase list, **Start** previews the selected item. Finish Mary's
explanation with **A** to see a tool's requirements and base times. Marc
shows the car, specifications and condition. **Left/Right** changes detail
pages and **B** returns to the list. Press **A** to buy a tool or open
Marc's purchase dialogue. In London, **C** switches between buying and
selling tools. At Marc's, choose **Ich verkaufe...** to offer a car.

At **Cars & Vans**, enter the **Werkstatt** and select **Werkstatt**
below the three exits. Choose an overhaul, a single part or new paint.
Repairs cost one installment up front and another every half second.
Press **A** or **B** to stop. Approving a repaint spends the money even
if you cancel the color choice. [Passwords](genesis/PASSWORDS.md) keep
your car's condition and paint after you sell it.

In the planner, use the D-pad to record steps. **X/Y** cycle through
nearby targets. **A** records the suggested action. **Z** lists actions,
tools and loot for the selected target. Browse with the D-pad, confirm
with **A** or cancel with **B**. **C** opens commands to switch burglars,
wait, close an object, drop loot or clear a track. **B** undoes one
step or action. On an empty track it leaves the
planner and keeps the other tracks.

For **Warten**, choose a preset with Left/Right. Press **Z** for fine
adjustment. Up adds a second and Down subtracts one. Right adds a third
of a second and Left subtracts one. Confirm the wait with **A**.

Press **Start** for **Vorschau**. **A** changes burglar, **X/Y** jump
between actions, Left/Right step one tick and Up/Down move one second
back or forward. **C** rewinds to zero and **Z** jumps to the end of the
selected track. **B** returns to editing. Press **Start** again to ask
for confirmation. **B** or **C** cancels. **A** starts the burglary from
the beginning and consumes the draft. Even an empty plan counts.

In London, committing costs **18 days, 20 hours and 33 minutes**. Leaving
organization without committing costs **7 hours and 23 minutes**. Editing
and reviewing carry no separate charge. During a burglary, **A** changes
the view and holding **C** speeds up playback to 32×. An alarm, injury,
lookout warning or forced rest returns playback to normal speed. When
you see **loslassen: x1**, release **C** and hold it again. **X** pauses
for the last 32 crew reports. Scroll with **Up/Down** and resume with
**X** or **B**. You can't undo a live
attempt. Press **Start** and confirm with **A** to flee, or press **B**
to resume. Finishing away from the car can force an emergency escape.

Watch the moving squares in the planner and during playback. A burglar
inside a red and gold square can be photographed. A mask reduces the
evidence. Cutting power disables the connected lights. Dashed white
squares carry no photo risk.

Press **C**, then **X** to leave with a draft. Return to the same building
with the same car, driver, crew and equipment to continue. **C**, then
**Y** asks to discard the draft. Confirm with **A** or cancel with **B**.
There is room for one draft. It survives a trip to the title screen.
Powering off erases it, even if you wrote down the campaign password.

The **safe** is straight ahead past the door, facing up at X 90, Y 86.
Use a crowbar in the full planner to take £90 and a £100 box of cigars.
The register holds another £190. Take the cash and cigars to dealers
in London. A crowbar opens all three locks. An axe opens the door
and a hammer opens the register.

At **Fahndung**, press **C** for details. Use **Left/Right** to check the
pursuit, each burglar's traces, questioning and the car search. **B**
returns to the summary. Reading the report takes no game time. Police
remember people and vehicles between jobs, even after a password restore.

Press **A** on the summary to continue. **Start** skips through
the first job's dialogue. Press **Start** again to skip the phone call.
You can get a password at the hotel before you meet the sailor.
Leaving for Holland Street brings up his question. **Start** stops
there. Choose your answer with Up/Down and press **A**.
Your share of each sale is paid only when you accept
the dealer's offer. You can keep either item or both.

Choose **London erkunden** at the hotel to resume street travel.
Press **A** or **Start** to take the selected exit. Closed doors cost
no time. On a taxi row, **A** walks to the taxi. Where **Taxi rufen**
appears, **Start** calls it instead. Both actions take the same time;
only a call can sound the horn. **B** in a taxi cancels the ride and
still costs 20 minutes.
To return, walk or ride to Holland Street, enter the hotel, then go to
your room. **B** there opens the hotel menu. Where the
street menu offers waiting, tap **C** for an hour or hold it for up to
16 hours. Release it to stop. If someone arrives, release **C** and press
it again to keep waiting, or press **B** to stop. Where shown, press
**X** to look around or inspect people and **Y** to talk to someone
present. Use **Left/Right** to change pages, **A** to ask a question
and **B** to leave. Looking costs one minute; talking costs seven.

To find a crew for the next job, use **Y** in person or **Z** in the
hotel room to telephone someone Matt knows. Each call takes four minutes.
You can redial immediately if the line is busy. Ask about a **Job**,
choose the group size including Matt, and accept or decline the share.
Only people who agreed appear in organization. Hire the driver again
after a job. Tools can injure a burglar during playback. Practice improves
the skills of the person doing the work, even if a partner carries the
loot. Passwords save those gains. Health and panic reset for each job.

Outside a target, choose **Beobachten** to follow patrols and events.
**A** or **Start** advances the three-entry log. **B** requests a stop;
the initial search still runs to the first scheduled event. **C** finishes
the 24-hour watch. Ordinary jobs need at least 128 knowledge to plan.
Buckingham Palace requires the plans from Downing Street. Inside,
**Umsehen** shows what Matt has learned. Press **A** to cycle known
objects or **Left+A** to go back. **Z** shows details; **Left/Right**
pages through the contents and **B** returns to the map. **X** cycles
alarm and power networks, **Y** toggles guard routes and **C** changes
floors. Press **B** on the map to leave.

Open **Information** at the hotel or press **Left/Right** where the street
menu shows **Info**. Known contacts have a description; a file reveals
their statistics and skills. In **Beute**, press **A** for individual
items. Building estimates can change when you reopen
a record. During crew
playback with a radio, press **Up** to pause and choose a message.

In story scenes marked **C Kürzen**, press **C** to skip dialogue up
to the next decision. During a timed story picture, press **A**, **B**
or **Start** to advance. Escape pictures play through automatically.
After the ninth burglary you still choose where
to go and when to wait. In your room, **B** opens the menu to save or
resume the journey. In Southampton, **Nachdenken (Information)** lets
you check records without passing time. Once the Tower assignment
arrives, you can plan immediately or spend time observing the building.

See the [controls and opening route](genesis/HARDWARE.md#six-button-route),
[port status](genesis/PLAN.md) and [distribution review](genesis/DISTRIBUTION.md).
The local review packages are unpublished.

## Roadmap
The overall goal is to make the game accessible for more people either for gaming or for modding.

1. Prebuilt Releases
    - [ ] MacOSX
    - [ ] Linux
    - [ ] Windows
    - [ ] Web (WASM): [theclue.netlify.app](https://theclue.netlify.app)
        - [x] Saving should work
        - [ ] Plans should work
        - [ ] Audio should work on start
    - [ ] Steam?
    - [ ] iOS?
2. Improve Graphic System
    - [ ] Allow pictures with 640x200 px and change base resolution to 640x240
    - [x] Use SDL Image for Image loading, to allow PNG images
    - [ ] Increase color depth from 8bit to 16bit or 32bit
3. Improve Audio / Music system
    - [ ] Change Music files to ogg or similiar
    - [ ] Full voice output (all dialogs, all characters) in German, English
4. Ongoing Changes
    - [ ] Find better names for functions and variables
    - [ ] Make code readable
    - [ ] Rewrite (parts like story code) in python

## CREDITS
```
Idea & concept:  ...and avoid panic by
Programming:     Helmut Gaberschek, Kaweh Kazemi
Graphics:        Markus Hudolin
Story:           Karam Nada
Sound & music:   Hannes Seifert

SDL conversion:  Oliver Gantert (LucyG)
Contributions:   Baris Elmas (devkid82)
Ronny Thiemann (templer)
Thomas Trummer (LordSkaven)
Playtesting:     Baris Elmas (devkid82) - first to finish German version
Martin Banas (srandista) - first to finish Czech version
Neno - bug reporter
MvGulik - Linux+Wine bug reporter

IFF ANIM decoder C++ class by Markus Wolf (murkymind.de)
Ported to C by Oliver Gantert.

HSC music player by Thomas Trummer
The fmopl YM3812 emulator from MAME is under a no distribution for profit
license contained in the included 'mame.txt' file.
```

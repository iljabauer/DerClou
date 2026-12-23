# Genesis port decisions

These are design choices for the port. [Differences](DIFFERENCES.md) describes
the reviewed cartridge (`a900a88b`) compared with German Profi SDL. An agreed
change here does not mean it has been implemented or tested.
Track implementation and verification in [TASKS.md](TASKS.md).

**Controller requirement:** The target is now a **six-button pad throughout
the game** (decision 25). The three-button instructions and tests for the
current build describe the previous target.

## Saving

1. **Keep passwords as the only campaign save method.** Preserve the ROM-only
   cartridge design. Players can resume after powering off without battery
   RAM or other writable cartridge storage. Accept the cost of entering
   longer codes on the controller.
2. **Keep one burglary draft in work RAM.** Allow the player to leave and
   resume a compatible plan during the session. Confirm before replacing or
   discarding it. Power-off loses the draft; passwords exclude it. Check the
   RAM budget with the largest supported plan.
3. **Add a password checkpoint at kiosk organization** after accepting
   Briggs's offer. Retain the hotel, interrupted journey and final job
   checkpoints.

## Title screen

4. **Hide revealing extras behind a controller sequence.** Gate the free
   building atlas, Starford radio exercise, successful example plan and
   solo ending preview, including their direct shortcuts.
5. **Repeat the entire sequence `C → A ← A ↑` three times** (18 presses,
   starting at the title). Unlock for the current session until power-off.
   Preserve normal C password entry; test for input conflicts.
6. **Remove solo practice** (`Direkt zum Pub`), including from the unlocked
   extras. Introduce the kiosk through the campaign.

## Opening and kiosk

7. **Use only the full planner.** Make the safe, both crew tracks and
   alternative tools available immediately. Remove the zoomed editor.
8. **Use regular organization.** Keep Briggs's gift, then apply normal
   car, recruitment and purchase rules. Remove the fixed car and driver
   restrictions and the shopping reset.
9. **Use ordinary investigation, shares and dealer rules.** Calculate the
   result from the crew's actual work. Allow unsold loot, including cash,
   to carry into London.
10. **Carry actual history into London.** Preserve visits, transactions and
    story choices. Show relevant scenes and allow quick text advance, but
    stop at decisions, including the sailor exchange. Avoid reconstructing
    the trip from the payout or marking unseen events as completed.

## London

11. **Travel on foot or by taxi.** Remove direct hotel visits and instant
    return. Apply journey time, opening hours and story encounters.
12. **Restore Look and Talk** using paged menus for scenes, people, questions
    and offers. Include the opportunity to meet Luthmilla and sell Marx's bones.
13. **Restore resident movement and arrival notices.** Players can stop
    waiting to speak to someone who arrives.
14. **Restore the hotel telephone.** Select known contacts by name. Apply
    the original time cost, busy lines and unanswered calls.
15. **Recruit individually through conversation.** Track time, refusals,
    sympathy and offer history. Choose the crew from available recruits.
16. **Restore all garage services.** Include overhaul, body, tyre and engine
    repair, and repainting. Apply original costs and retain changes.
17. **Restore both organization time charges** from
    [`StdHandle(PLAN)`](../src/gameplay/gp_app.c): 27,153 game minutes on
    commitment or 443 on leaving organization without a job. Apply the
    appropriate charge once, including at the kiosk.
18. **Separate planning from commitment.** Remember valid car and crew
    selections. Allow review and editing before explicitly starting the job.
19. **Show full details on paged numeric screens.** Include individual loot,
    available contact information and skills, including lookout ability in
    crew selection. Use knowledge and chance for building estimates.
20. **Keep shop lists and Start previews.** Restore transaction dialogue,
    pricing rules, refusals and time costs for shops and dealers.

## Observation and maps

21. **Remove the one-hour `Besichtigen` shortcut**, including at the Tower.
    Earn knowledge through observation and story events. The secret atlas
    remains outside the campaign.
22. **Keep the three-entry observation log.** A advances, C finishes the
    watch and B reliably requests a stop. Preserve schedules and game time.
23. **Restore object details and switchable map overlays.** Show contents,
    alarm and power links and guard routes where allowed. Limit selection
    to known objects.

## Controls and planning

24. **Cycle nearby targets with X/Y** in opposite directions. A takes the
    suggested action, Z lists all actions for the selected target, B undoes,
    C opens crew commands and Start opens review.
25. **Require a six-button pad for the whole game.** Detect a three-button
    controller and show the requirement. Update on-screen prompts, emulator
    mappings and tests. The title sequence in decision 5 stays unchanged.
26. **Provide an interactive timeline.** Show each burglar's actions and
    durations, seek through the preview, return to editing or commit.
27. **Keep wait presets and add fine adjustment** by whole seconds or
    individual one-third-second ticks.
28. **Commitment is final, including at the kiosk.** No free live rewind.
    Apply original consequences to unfinished and empty attempts. Keep
    confirmation for voluntary emergency flight.
29. **Keep up to 32× playback.** Drop to normal speed on alarms, lookout
    warnings or forced rest. Require releasing and pressing C again to resume
    fast-forward.

## Simulation and consequences

30. **Use one ongoing gameplay random sequence.** Save its state in the
    password. Keep previews and cosmetic draws separate. Target the original
    odds without requiring identical platform-specific random numbers.
31. **Restore live work and injury risks.** Use variable work durations,
    injury checks, combat health loss and condition-dependent fatigue during
    the job. See decision 35 for the boundary between jobs.
32. **Restore moving spotlights.** Include visible paths, power controls,
    contact in darkness, masks and police evidence. Simplify beam rendering
    if needed while showing the actual danger area.
33. **Restore the Seniorenheim interruption** at 200 seconds (tick 600)
    if still underway, including the picture, message and forced flight.
34. **Carry police memory across jobs and passwords.** Track recognition
    per person and suspicion per car.
35. **Persist learned skills only** among skill, health and panic changes.
    Record skill gains from actual work in passwords. Reset health and panic
    between jobs. Police memory and relationships are separate.
36. **Show a brief police result with optional details.** Include pursuit,
    traces per burglar, questioning and car search. Preserve player choices.

## Story and presentation

37. **Restore player control during flight after job nine.** Allow travel,
    waiting and Southampton Information under the original conditions.
38. **Restore full scenes and alternate endings.** Include the original
    order and conditions, dossiers, Walrus guests and greetings, and ending
    dialogue. Allow rapid advance and skips that preserve player choices.
39. **Try the unbanked 4 MiB cartridge first.** Measure after removing
    unused features and optimizing data. Bring any capacity conflict back
    for a decision before cutting features or changing cartridge hardware.
40. **Keep colored pins** for burglars and guards in planning and playback.
41. **Aim for all available original pictures**, including distinct interiors
    and scripted picture changes. Review any size conflict before omissions.
42. **Use timed stills with sound** for missing animated story events such
    as the Jaguar explosion, Walrus kiss and sleep transitions. Preserve
    event durations. Keep the existing animated intro and London locations.
43. **Keep the current German text layout**, including existing glyph
    substitutions and shortened names. Update button prompts for decision 25.

## Audio

44. **Use text for all speech.** Remove all 23 voice clips, including
    the intro and Victoria Station narration. Retain subtitles, music and
    effects. Verify that every spoken line is readable without audio,
    especially during the intro.
45. **Refine the Genesis arrangements of all 31 scores.** Prioritize
    recognizable melodies, bass and rhythm, using PSG where helpful.
    Preserve tempo, pitch slides and loop points.
46. **Restore original music selection.** Rotate the three street tracks
    and match planning, burglary, result and story triggers. Keep music
    selection independent of gameplay randomness.
47. **Use original sound effects and triggers only.** Restore missing
    effects, including taxi variants, telephone and birthday cues. Drop
    added kiosk effects. Prioritize alarms during fast playback.
48. **No sound menu.** Leave volume control to the TV or emulator.

## Opening, feedback and edition

49. **Use ordinary London systems from Victoria Station onward.** Keep
    original story locks. Allow cancellation before confirming a response;
    confirmed answers stand.
50. **Add scrollable message history.** Show urgent warnings immediately
    on the compact display. Retain recent crew reports and action messages,
    including simultaneous reports.
51. **Ship German Profi only.** Keep the edition and language built in.
    Omit desktop configuration, debug and design modes.

## Engineering constraints and verification

These are implementation considerations from the comparison, separate
from the decisions above.

- The tile display, palette limits, FM/PSG sound hardware and separate
  64 KiB work RAM and VRAM budgets require adaptation. None of these
  limits alone requires removing London activities or changing job outcomes.
- The [reviewed build's measurements](SCRATCHPAD.md#cartridge-validation--2026-12-23)
  show 126,264 bytes free in ROM. Removing 1,446,279 voice sample bytes
  should free roughly 1.38 MiB more before other changes. Check the linked
  image before relying on that space. ROM space cannot hold a mutable draft.
- Measure draft and timeline memory together with the live simulation.
  Test password length and restoration across both regions with a long
  campaign, including garage changes, relationships, police history, skills
  and random state. Earlier password lengths describe the previous format.
- Use the German Profi SDL reference for gameplay comparisons. The documented
  car-capacity overflow is unreachable with ordinary Profi data. Treat safe
  arithmetic and bounds checks as engineering safeguards.

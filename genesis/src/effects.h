#ifndef CLOU_EFFECTS_H
#define CLOU_EFFECTS_H

typedef enum
{
    SFX_KNOCK, SFX_ALARM, SFX_POLICE, SFX_CAR, SFX_TAXI, SFX_RING, SFX_BLAST,
    SFX_BRILLE, SFX_STREICH, SFX_DARTH, SFX_BIRTHD1, SFX_BIRTHD2, SFX_WC,
    SFX_COUNT
} Effect;

// One channel. During playback the police horn takes precedence over
// the siren, and both take precedence over incidental action sounds.
// Call after audioInit(); audioTick() handles playback, including tile uploads.
void effectsPlay(Effect cue);
void effectsStop(void);

// Music driver only.
void effectsInit(void);
void effectsTick(void);

#endif

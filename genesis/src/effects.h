#ifndef CLOU_EFFECTS_H
#define CLOU_EFFECTS_H

typedef enum
{
    SFX_KNOCK, SFX_TOOL, SFX_DOOR, SFX_TILL, SFX_LOOT,
    SFX_ALARM, SFX_POLICE, SFX_CAR, SFX_TAXI, SFX_RING, SFX_BLAST,
    SFX_COUNT
} Effect;

// Nonblocking one-shots. The newest request replaces any unbuffered audio.
// Call after audioInit(); audioTick() handles playback, including tile uploads.
void effectsPlay(Effect cue);
void effectsStop(void);

// Music driver only.
void effectsInit(void);
void effectsTick(void);

#endif

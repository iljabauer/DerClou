#!/bin/sh
# Standalone diagnostic. No SGDK project or desktop build tree needed.
set -eu
cd "$(dirname "$0")/../.."
out=build/genesis/sdl
mkdir -p "$out"
for name in panel london residents market talk streets buildings portraits followup observation dealer patrols; do
    python3 -B "tools/genesis/convert_$name.py" "$out"
done
python3 -B tools/genesis/convert_story.py "$out/narrative_data.h"
python3 -B tools/genesis/convert_tools.py "$out/tool_text.h"
python3 -B tools/genesis/convert_garage.py "$out/garage_text.h"
for name in game starford; do
    python3 -B "tools/genesis/convert_$name.py" "$out/${name}_data.h"
done

set -- sh -ec '
    out=build/genesis/sdl
    src=genesis/src
    "${CC:-cc}" -std=c11 -O2 -Wall -Wextra -Werror -I"$src" -I"$out" \
        $(sdl2-config --cflags) genesis/sdl/*.c "$src"/game.c "$src"/market.c \
        "$src"/london.c "$src"/walk.c "$src"/narrative.c "$src"/organize.c \
        "$src"/agency.c "$src"/conversation.c "$src"/garage.c "$src"/garage_ui.c \
        "$src"/chapters.c "$src"/followup.c "$src"/opening_events.c \
        "$src"/observation.c "$src"/observation_data.c "$src"/observation_ui.c \
        "$src"/information.c "$src"/talk_text.c "$src"/campaign.c "$src"/aftermath.c "$src"/police.c "$src"/buildings.c \
        "$src"/mission.c "$src"/patrols.c "$src"/starford.c "$src"/crew.c "$src"/kiosk_result.c "$src"/job.c \
        "$src"/lookout.c "$src"/residents.c $(sdl2-config --libs) -o "$out/preview"
    exec "$out/preview" "$@"
' preview "$@"
if [ -n "${SDL_IMAGE:-}" ]; then
    exec docker run --rm --pull=never --user "$(id -u):$(id -g)" -v "$PWD:/repo" -w /repo "$SDL_IMAGE" "$@"
fi
exec "$@"

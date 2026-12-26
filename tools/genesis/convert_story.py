#!/usr/bin/env python3
"""Compile German story sections and the Profidisk scene graph for narrative.c."""

import argparse
import struct
import textwrap
from pathlib import Path

from convert_game import DATA, records


def sections(name):
    raw = (DATA / 'TEXTS' / (name + '.TXT')).read_bytes()
    result = {}
    for line in bytes(c ^ 0x75 for c in raw).decode('cp437').splitlines():
        if line == '^':
            break
        if line.startswith('#'):
            key = line[1:]
            if name == 'STORY_0D' and key in result:
                raise ValueError(f'Duplicate section {key}')
            lines = result[key] = []
        elif result and not line.startswith(';'):
            lines.append(line.strip())
    return result


def glyphs(text):
    text = text.translate(str.maketrans({'ä': '\177', 'ö': '\200', 'ü': '\201',
                                        'Ä': 'Ae', 'Ö': 'Oe', 'Ü': 'Ue', 'ß': 'ss'}))
    if any(not 32 <= ord(c) <= 129 for c in text):
        raise ValueError(f'Unsupported glyph in {text!r}')
    return text


def literal(text):
    return '"' + ''.join(c if 32 <= ord(c) < 127 and c not in '\\"?' else f'\\{ord(c):03o}'
                         for c in text) + '"'


def layout(key, lines):
    # One row for the speaker and two for spacing/controls. Reflow prose,
    # retaining paragraph boundaries, the credits and individual responses.
    choices = sum(line.startswith('*') for line in lines)
    if not lines or (choices and choices != len(lines)):
        raise ValueError(f'Empty or mixed dialogue {key}')
    if choices:
        answers = [textwrap.fill(glyphs(line[1:].strip()), 36) for line in lines]
        if not all(answers) or sum(1 + a.count('\n') for a in answers) > 7:
            raise ValueError(f'Choices overflow {key}')
        return '\0'.join(answers), choices
    if key in ('THE_EDGE', 'SOME_CREDITS'):
        paragraphs = lines
    else:
        paragraphs = []
        for line in lines:
            if not line or not paragraphs or not paragraphs[-1]:
                paragraphs.append(line)
            else:
                paragraphs[-1] += ' ' + line
    return '\n'.join(textwrap.fill(glyphs(p), 38) for p in paragraphs if p), 0


# BUSINESD: DoneParking, tcBuyCar, tcSellCar, tcBuyTool, tcSellTool and
# tcSpendMoney. Bubble resets the portrait to Matt after every speech.
SHOP = {
    'PARKING': 9801, 'ES GEHT UM..': 9801, 'AUTOKAUF': 9801, 'NACH_AUTOKAUF': 9801,
    'VERKAUF': 9801, 'NO MONEY': 9801, 'MATT_HAS_NO_TOOL': 9801,
    'AUSVERKAUFT': 9824, 'GOOD TOOL': 9824, 'ANGEBOT_WERKZ': 9824,
    'NO_CAR': 9832, 'SELL_HERE': 9832, 'GOOD CAR': 9832, 'ANGEBOT': 9832,
}


def speaker(key):
    if key in SHOP:
        return SHOP[key], None
    # story.c Say calls. Return TCMAIN person and optional picture override.
    if key in ('THE_END_MONASTERY', 'PRISON_MONASTERY'):
        return 9801, 155
    if key == 'SOME_CREDITS':
        return 'Eilbrief', 151
    if key == 'DEALER_IS_AFRAID':  # actual dealer chosen at runtime
        return 'Hehler', 0
    if key == 'A_CALL_FOR_YOU':
        return 9844, 144
    if key.startswith('CALL_BRIGGS'):
        return 9805, 144
    if key.startswith('DEALER_') and 'MATT' not in key:
        return 9825, 144
    if key.startswith('SAILOR_GLUDO'):
        return 9822, 126
    if key == 'READ_TIMES_GLUDO':
        return 9822, 124
    if 'OLD' in key or key.startswith(('READ_TIMES_', 'DART_JAEGER_')) or key in (
            'AFTER_MEETING_BRIGGS', 'BRIGGS_MR_WHISKY', 'KLOSTER', 'THE_EDGE', 'LOBHUDEL',
            'FAHNDUNG', 'DEADLOCK', 'THE_END_PRISON'):
        return 36, None
    if key in ('ABT', 'EVIL_MATT_ABT'):
        return 9848, None
    if 'MATT' in key or key in ('Bye', 'AEHHH', 'MILLIONAIRE', 'THE_KEY_PLEASE',
                                'NO_PLAN', 'NO_CAR_FOR_PLAN', 'LOVELY_TAXI',
                                'THANKS_FOR_KEY', 'DANNER_2', 'DANNER_3', 'SO_EIN_SCH'):
        return 9801, None
    if key.startswith('HOTEL_ANT') or key in ('I_LL_FETCH_THE_KEY', 'YOU_HAVE_NO_MONEY', 'A_LETTER_FOR_YOU'):
        return 9844, None
    if key.startswith('POLI_ANT') or 'GLUDO' in key or key == 'BUSINESS_BYE':
        return 9822, None
    for prefix, person in [('BRIGGS_BRIGGS', 9805), ('FREE_TICKET', 9821), ('DANNER_', 9817),
                           ('RAID_POLICE', 9847), ('DART_GRULL', 9831), ('KARL_MARX', 9842)]:
        if key.startswith(prefix):
            return person, None
    raise ValueError(f'Unknown speaker for {key}')


def offer_layout(key, lines):
    # Wrap at the largest possible amounts: 16-bit prices, eight digits
    # for day / 365. The cartridge inserts the digits in agency.c:showOffer.
    template = ' '.join(lines)
    widths = (5, 8, 5) if key == 'ANGEBOT' else (5,)
    if template.count('%ld') != len(widths) or '#' in template:
        raise ValueError(f'Unexpected offer template {key}')
    padded = template.replace('%ld', '%s') % tuple('#' * n for n in widths)
    text, choices = layout(key, [padded])
    if choices or len(text) >= 128:
        raise ValueError(f'Invalid offer layout: {key}')
    return text.replace('########', '%ld').replace('#####', '%ld'), 0


def extra_sections():
    # Cross-file calls from London, Gludo, prison and the credits interrupt.
    business = sections('BUSINESD')
    extras = {'BUSINESS_BYE': business['Bye'], 'LOVELY_TAXI': business['LOVELY_TAXI'],
              'THE_END_PRISON': sections('STORY_1D')['THE_END_PRISON'],
              'PRISON_MONASTERY': sections('STORY_1D')['THE_END_MONASTERY']}
    for key in SHOP:
        extras[key] = business[key]
    credits = sections('THECLOUD')
    for key in ('A_LETTER_FOR_YOU', 'SOME_CREDITS', 'SO_EIN_SCH', 'NO_PLAN', 'NO_CAR_FOR_PLAN'):
        extras[key] = credits[key]
    return extras


def write_dialogue(out):
    story = sections('STORY_0D')
    if len(story) != 118:
        raise ValueError('Unexpected STORY_0D section count')
    extras = extra_sections()
    names = sections('TCMAINOD')
    main = dict(records('TCMAIN.DAT'))
    size = answers = 0
    out.write('static const NarrativeText texts[] = {\n')
    for table in (story, extras):
        for key in sorted(table):
            wrap = offer_layout if key in ('ANGEBOT', 'ANGEBOT_WERKZ') else layout
            text, choices = wrap(key, table[key])
            person, picture = speaker(key)
            if isinstance(person, int):
                if picture is None:
                    picture, = struct.unpack_from('<H', main[person])
                person = names[str(person)][0] if person != 36 else 'Matt Stuvysunt (Erzähler)'
            person = glyphs(person)
            if not text or len(person) > 38 or picture > 255:
                raise ValueError(key)
            out.write(f'    {{{literal(key)}, {literal(person)}, {literal(text)}, {picture}, {choices}}},\n')
            size += 14 + len(key) + len(person) + len(text) + 3
            answers += choices
    out.write('};\n')
    print(f'Story: {len(story)} sections + {len(extras)} cross-file cues, {answers} responses')
    return size


def write_scenes(out):
    # gp.c PrepareStory, LoadSceneforStory. Ignore saved pointers, sample,
    # animation and unused day/time fields as the original CheckConditions does.
    raw = (DATA / 'DATA/TCSTORY.PC').read_bytes()
    count, _, day, start = struct.unpack_from('<4I', raw, 28)
    if (count, day, start) != (131, 712878, 58):
        raise ValueError('Unexpected TCSTORY.PC header')
    pos = 48
    record = struct.Struct('<I20s12xiII8xI4xIIHHB8xi')
    rows = {}
    links = []
    for _ in range(count):
        event, name, at, yes, no, exits, mask, minutes, limit, seen, prob, loc = record.unpack_from(raw, pos)
        pos += record.size
        name = glyphs(name.split(b'\0')[0].decode('latin1'))
        n = yes + no + exits
        ids = struct.unpack_from(f'<{n}I', raw, pos)
        pos += n * 4
        if seen or not event or event in rows:
            raise ValueError(f'Unexpected scene {name}')

        # PatchStory, non-demo German Profi edition.
        if event == 26214400:
            at = 3
        elif event == 26738688:
            at = 7
        elif event == 21495808:
            mask |= 2
        elif event == 50855936:
            loc = 75
        elif event in (47185920, 47448064):
            if n:
                raise ValueError('Unexpected barracks links')
            if event == 47185920:
                loc, mask, minutes, ids = 65, 265, 57, (47448064,)
            else:
                loc, mask, minutes, ids = 66, 15, 17, (47185920,)
            exits = 1
        fields = (-1 if minutes == 0xffffffff else minutes, mask, limit, loc, at, prob, yes, no, exits, len(links))
        struct.pack('<hHHbb4BH', *fields)  # check ranges before writing C initializers
        rows[event] = name, fields
        links.extend(ids)
    if pos != len(raw) or list(rows) != sorted(rows):
        raise ValueError('Unexpected scene layout or order')
    index = {event: i for i, event in enumerate(rows)}
    out.write('const NarrativeScene narrativeScenes[NARRATIVE_SCENES] = {\n')
    for event, (name, fields) in rows.items():
        out.write(f'    {{{event}UL, {literal(name)}, ' + ', '.join(map(str, fields)) + '},\n')
    out.write('};\nstatic const uint8_t links[] = {\n')
    for i in range(0, len(links), 16):
        out.write('    ' + ', '.join(str(index[x]) for x in links[i:i + 16]) + ',\n')
    out.write('};\n')
    print(f'Story: {count} scenes, {len(links)} condition/successor links')
    return sum(22 + len(name) + 1 for name, fields in rows.values()) + len(links)


def generate(path):
    if path.suffix != '.h':
        path /= 'narrative_data.h'
    path.parent.mkdir(parents=True, exist_ok=True)
    with path.open('w', encoding='ascii') as out:
        out.write('// Generated by convert_story.py; private to narrative.c.\n')
        size = write_scenes(out) + write_dialogue(out)
    print(f'Story: {size} bytes of tables before string pooling (68000)')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('path', type=Path)
    generate(parser.parse_args().path)

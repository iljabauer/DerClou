#!/usr/bin/env python3
"""Compile German Profi Look and DynamicTalk for talk_text.c."""

import argparse
import re
import struct
import textwrap
from pathlib import Path

from convert_buildings import relations
from convert_london import scenes
from convert_story import DATA, glyphs, literal, records, sections


def prose(lines):
    # Four words split across physical lines. Leave spaced dashes alone.
    return re.sub(r'(?<=\w)-\n(?=\w)', '', '\n'.join(lines)).replace('\n', ' ')


def wrapped(text, width=38):
    if not text:
        raise ValueError('Empty speech')
    return textwrap.fill(glyphs(text), width, break_on_hyphens=False)


def parse(lines):
    topics = []

    def keyword(match):
        before, word, after = match.groups()
        if max(int(before), int(after)) > 255:
            raise ValueError(f'Bad Known thresholds: {match[0]}')
        topics.append((word, int(before), int(after)))
        return word

    text = re.sub(r'\[([0-9]{3})([^\[\]]+?)([0-9]{3})\]', keyword, prose(lines))
    if '[' in text or ']' in text or len(topics) > 5:
        raise ValueError(f'Unexpected DynamicTalk markup: {text}')
    return wrapped(text), topics


def descriptions():
    # txtGoKey falls back to txtGoKeyN's first prefix match (notably Kiosk).
    # The *action* is still overridden by DoneInsideHouse in regular interiors.
    names = (DATA / 'TEXTS/LOCATION.LST').read_text('cp437').splitlines()
    houses = sections('HOUSEDED')
    graph = scenes()
    keys = []
    for nr, name in enumerate(names):
        key = None
        if graph.get(nr, (0, 0))[1] & 8:
            key = name if name in houses else next((k for k in houses if k.startswith(name)), None)
            if key is None and nr not in (8, 65, 66):  # taxi and Starford have custom menus
                raise ValueError(f'Missing scene description: {nr} {name}')
        keys.append(key)
    if len(keys) != 82 or set(keys) - {None} != set(houses):
        raise ValueError('Unexpected HOUSEDED coverage')
    return [wrapped(prose(houses[k])) if k else None for k in keys]


def conversations(books, business):
    main = dict(records('TCMAIN.DAT'))
    names = sections('TCMAINOD')
    looks, skills = sections('LOOKD'), sections('ABILITYD')
    jobs = sections('TCMAINED')['enum_JobE']
    # tcMyJobAnswer uses the leading space in each job, stripped by sections().
    if business['MY_JOB_IS'] != ['Ich bin%s.'] or jobs[10] != 'Unbekannt':
        raise ValueError('Unexpected job template')

    # Intern a node before following links: a reply can revisit earlier topics.
    nodes, edges, index = [], [], {}

    def visit(book, name, key):
        if key in ('STANDARD_UNKNOWN', 'STANDARD_KNOWN'):
            if books[0][key] != books[1][key] or '[' in prose(books[0][key]):
                raise ValueError(f'Cannot share {key}')
            book = 0
        if (book, key) in index:
            return index[book, key]
        text, topics = parse(books[book][key])
        number = index[book, key] = len(nodes)
        first = len(edges)
        nodes.append((text, first, len(topics)))
        edges.extend([None] * len(topics))
        for i, (word, before, after) in enumerate(topics):
            target = visit(book, name, name + '_' + word)
            edges[first + i] = glyphs(word), target, before, after
        return number

    people = []
    workers = []
    works = {p: place for p, place, _ in relations('TCMAIN.REL')[20]}
    for person in range(9802, 9859):
        name = names[str(person)][0]
        # database.c: picture, job, sex, 13 attributes, TalkBits, TalkFileID, old health.
        job, bits, book = struct.unpack('<2xH15xIBx', main[person])
        if bits & ~15 or (bits & 8 and name not in skills):
            raise ValueError(f'Unexpected TalkBits for {name}: {bits}')
        greeting = []
        for suffix in ('_UNKNOWN', '_KNOWN'):
            # DynamicTalk uses txtKeyExists (exact match), even for misspellings.
            key = name + suffix if name + suffix in books[book] else 'STANDARD' + suffix
            greeting.append(visit(book, name, key))
        if person in works:
            nr, = struct.unpack_from('<I', main[works[person]])
            workers.append((person, nr, visit(book, name, name + '_BUSINESS')))
        job_text = business['NO_JOB'][0] if job == 10 else business['MY_JOB_IS'][0] % (' ' + jobs[job])
        ability = wrapped(prose(skills[name])) if name in skills else None
        people.append((wrapped(prose(looks[name])), wrapped(job_text), ability, *greeting))
    if len(nodes) > 256 or len(workers) != 1 or len(works) != 1:
        raise ValueError('TalkPerson index or PersonWorksHere changed')
    if len(looks) != len(people) or len(skills) != sum(bool(p[2]) for p in people):
        raise ValueError('Unexpected person text coverage')
    return people, nodes, edges, workers[0], index


def choices(lines):
    if not all(s.startswith('*') for s in lines):
        raise ValueError(f'Missing menu markers: {lines}')
    return [wrapped(s[1:].strip(), 36) for s in lines]


def prompts(b):
    game = sections('THECLOUD')
    menu = sections('MENUD')['Mainmenu']
    if b['GENUG_2'] != game['UMSEHEN'][2:]:
        raise ValueError('Different Look exit labels')
    return [
        *choices(b['STD_QUEST']), *choices(b['Bye_says_Matt']),
        *choices(game['UMSEHEN']), wrapped(prose(b['NOBODY TO SEE'])),
        wrapped(prose(b['NOBODY HERE'])), *choices(b['NO_CHOICE']),
        *choices(b['PERS_ANZ']), *choices(b['NEW_THEEF']), wrapped(prose(b['MY_OFFER'])),
        wrapped(prose(game['CONNECT_ME'])), *choices(b['DONT_CONNECT_ME']),
        wrapped(prose(game['POOR_MATT'])), wrapped(prose(b['ALREADY_PHONING'])),
        wrapped(prose(b['OCCUPIED'])), wrapped(prose(b['NOBODY_AT_HOME'])),
        wrapped(prose(b['HI_MATT'])), *(wrapped(menu[i], 36) for i in (2, 3, 7)),
    ]


def generate(path):
    if path.is_dir():
        path /= 'talk_data.h'
    books = [sections(f'TALK_{i}D') for i in range(2)]
    b = sections('BUSINESD')
    places = descriptions()
    people, nodes, edges, worker, index = conversations(books, b)
    # CalcRandomNr(0, 6) excludes the seventh template, the only one that differs.
    styles = [glyphs(q[1:].strip()) for q in books[0]['QUESTIONS'][:6]]
    offer = glyphs(prose(b['JOB_ANSWER'])).replace('%ld', '%s')
    if books[0]['QUESTIONS'][:6] != books[1]['QUESTIONS'][:6] or len(styles) != 6:
        raise ValueError('Unexpected question templates')
    for fmt in [*styles, offer]:
        if fmt.count('%') != 1 or '%s' not in fmt or len(fmt) - 2 + max(len(e[0]) for e in edges) >= 64:
            raise ValueError(f'Invalid template: {fmt}')
    labels = prompts(b)
    police = [wrapped(s) for s in b['IN_PRISON_ANSWER']]
    if len(labels) != 27 or len(police) != 5:
        raise ValueError('Unexpected standard dialogue')

    strings = set()

    def string(s):
        if s is None:
            return '0'
        strings.add(s)
        return literal(s)

    with path.open('w', encoding='ascii') as out:
        out.write('// Generated by convert_talk.py; private to talk_text.c.\n')
        for key, group in [('places', places), ('labels', labels), ('police', police), ('styles', styles)]:
            out.write(f'static const char *const {key}[] = {{\n')
            for s in group:
                out.write(f'    {string(s)},\n')
            out.write('};\n')
        out.write(f'static const char offer[] = {string(offer)};\n')
        out.write('static const TalkPerson people[] = {\n')
        for person, (look, job, ability, unknown, known) in enumerate(people, 9802):
            out.write(f'    {{{string(look)}, {string(job)}, {string(ability)}, '
                      f'{unknown}, {known}}}, // {person}\n')
        out.write('};\n')
        person, location, greeting = worker
        out.write(f'enum {{ WORKER = {person}, WORKPLACE = {location}, BUSINESS = {greeting} }};\n')
        out.write(f'static const TalkTopic topics[{len(edges)}];\n')
        out.write('static const TalkNode nodes[] = {\n')
        for text, first, count in nodes:
            pointer = f'topics + {first}' if count else '0'
            out.write(f'    {{{string(text)}, {pointer}, {count}}},\n')
        out.write('};\nstatic const TalkTopic topics[] = {\n')
        for word, target, before, after in edges:
            out.write(f'    {{{string(word)}, nodes + {target}, {before}, {after}}},\n')
        out.write('};\n')

    # 68000: 4-byte pointers, 2-byte structure alignment, merged literals.
    size = 10 * (len(nodes) + len(edges)) + 14 * len(people)
    size += 4 * (len(places) + len(labels) + len(styles) + len(police))
    size += sum(len(s) + 1 for s in strings)
    print(f'Look: {len(set(places) - {None})} descriptions, {sum(map(bool, places))} '
          f'location matches, {len(people)} people; Talk: {len(nodes)} speeches, '
          f'{len(edges)} topics, {len(labels)} prompts, ~{size} bytes of ROM data')
    for i, book in enumerate(books):
        unused = [k for k in book if not k.startswith('STANDARD_') and k != 'QUESTIONS'
                  and (i, k) not in index]
        print(f'TALK_{i}D: {len(unused)} unreachable personal sections')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('path', type=Path)
    generate(parser.parse_args().path)

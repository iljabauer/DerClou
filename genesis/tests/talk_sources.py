#!/usr/bin/env python3
"""Compare the compiled C reader against German DOS files, independent of the converter."""

import ctypes as c
import os
import re
import struct
import subprocess
from pathlib import Path


DATA = Path('gamedata')


def book(name):
    raw = (DATA / 'TEXTS' / (name + 'D.TXT')).read_bytes()
    result = {}
    for line in bytes(x ^ 0x75 for x in raw).decode('cp437').split('\r\n'):
        if line == '^':
            return result
        if line.startswith('#'):
            lines = []
            result.setdefault(line[1:], lines)  # txtGoKey chooses the first duplicate
        elif line and not line.startswith(';') and result:
            lines.append(line)
    raise ValueError(f'No terminator: {name}')


def compare(actual, text):
    expected = re.sub(r'(\w)-\n(\w)', r'\1\2', text).translate(str.maketrans({
        'ä': '\x7f', 'ö': '\x80', 'ü': '\x81', 'ß': 'ss', 'Ä': 'Ae', 'Ö': 'Oe', 'Ü': 'Ue'}))
    assert actual and actual.split() == expected.encode('latin1').split(), (actual, expected)


class Node(c.Structure):
    pass


class Topic(c.Structure):
    _fields_ = [('word', c.c_char_p), ('reply', c.POINTER(Node)),
                ('before', c.c_uint8), ('after', c.c_uint8)]


Node._fields_ = [('text', c.c_char_p), ('topics', c.POINTER(Topic)), ('count', c.c_uint8)]


def main():
    build = Path('build/genesis')
    reader = build / 'talk_text.so'
    subprocess.run([os.environ.get('CC', 'cc'), '-std=c11', '-O2', '-shared', '-fPIC',
                    '-I', build / 'project/inc', 'genesis/src/talk_text.c', '-o', reader], check=True)
    lib = c.CDLL(str(reader.resolve()))
    lib.talkGreeting.restype = c.POINTER(Node)
    for f in (lib.lookScene, lib.lookPerson, lib.talkQuestion, lib.talkAnswer, lib.talkOffer, lib.talkLabel):
        f.restype = c.c_char_p
    places = book('HOUSEDE')
    names = (DATA / 'TEXTS/LOCATION.LST').read_text('cp437').splitlines()
    for name in places:
        compare(lib.lookScene(names.index(name)), '\n'.join(places[name]))
    for i, name in enumerate(names):
        if lib.lookScene(i) and name not in places:
            key = next(k for k in places if k.startswith(name))
            compare(lib.lookScene(i), '\n'.join(places[key]))

    books = [book('TALK_0'), book('TALK_1')]
    looks, skills, people = book('LOOK'), book('ABILITY'), book('TCMAINO')
    jobs, business = book('TCMAINE')['enum_JobE'], book('BUSINES')
    game, menu = book('THECLOU'), book('MENU')['Mainmenu']
    prompts = [
        *business['STD_QUEST'], *business['Bye_says_Matt'], *game['UMSEHEN'],
        *('\n'.join(business[k]) for k in ('NOBODY TO SEE', 'NOBODY HERE', 'NO_CHOICE')),
        *business['PERS_ANZ'], *business['NEW_THEEF'], '\n'.join(business['MY_OFFER']),
        *game['CONNECT_ME'], *business['DONT_CONNECT_ME'], *game['POOR_MATT'],
        *('\n'.join(business[k]) for k in ('ALREADY_PHONING', 'OCCUPIED', 'NOBODY_AT_HOME', 'HI_MATT')),
        menu[2], menu[3], menu[7],
    ]
    for i, prompt in enumerate(prompts):
        compare(lib.talkLabel(i), prompt.lstrip('*'))
    assert lib.talkLabel(len(prompts)) is None
    buf = c.create_string_buffer(64)
    seen = set()

    def follow(person, key, ptr):
        node = ptr.contents
        if (person, key, c.addressof(node)) in seen:
            return
        seen.add((person, key, c.addressof(node)))
        text = '\n'.join(dialog[key])
        words = re.findall(r'\[([^]]+)\]', text)
        assert node.count == len(words)
        for i, token in enumerate(words):
            word = token[3:-3]
            text = text.replace('[' + token + ']', word)
            topic = node.topics[i]
            compare(topic.word, word)
            assert (topic.before, topic.after) == (int(token[:3]), int(token[-3:]))
            for style, template in enumerate(dialog['QUESTIONS'][:6]):
                compare(lib.talkQuestion(c.byref(topic), style, buf), template[1:] % word)
            follow(person, person + '_' + word, topic.reply)
        compare(node.text, text)

    count = 0
    with (DATA / 'DATA/TCMAIN.DAT').open('rb') as f:
        while True:
            header = f.read(12)
            if not header:
                break
            number, _, size = struct.unpack('<III', header)
            row = f.read(size)
            if not 9802 <= number <= 9858:
                continue
            count += 1
            name = people[str(number)][0]
            compare(lib.lookPerson(number), '\n'.join(looks[name]))
            job = int.from_bytes(row[2:4], 'little')
            answer = business['NO_JOB'][0] if job == 10 else business['MY_JOB_IS'][0] % jobs[job]
            compare(lib.talkAnswer(number, 1, 0), answer)
            for i, line in enumerate(business['IN_PRISON_ANSWER']):
                compare(lib.talkAnswer(number, 2, i * 52), line)
            if name in skills:
                compare(lib.talkAnswer(number, 3, 0), '\n'.join(skills[name]))
            dialog = books[bool(row[23])]
            for known, suffix in enumerate(('_UNKNOWN', '_KNOWN')):
                key = name + suffix if name + suffix in dialog else 'STANDARD' + suffix
                follow(name, key, lib.talkGreeting(number, 255, known))
            if number == 9832:
                follow(name, name + '_BUSINESS', lib.talkGreeting(number, 5, 0))
    assert count == 57 and len({addr for _, _, addr in seen}) == 251
    for percent in range(1, 91):
        compare(lib.talkOffer(percent, buf), '\n'.join(business['JOB_ANSWER']) % percent)
    print('Compiled Look and Talk match German source text, thresholds, templates and links.')


if __name__ == '__main__':
    main()

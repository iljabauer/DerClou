#include "travel.h"
#include "campaign.h"
#include "london.h"
#include "opening.h"
#include "panel.h"

// Commit the excursion only on meeting Briggs. B can still cancel the trip.
typedef struct
{
    GameState clock;
    unsigned char hotel, events, taxiIndex;
} Trip;

// TCSTORY.PC story durations (not the interrupted location's Dauer).
enum { FREE_TICKET = 10, RECEPTION = 10, MAMI = 21, POLICE = 27, DANNER = 36 };
enum { CANCEL = -1, WAIT_HOUR = -2, ROOM_PRICE = 10 };

static unsigned short press(unsigned short mask)
{
    unsigned short held = padRead();
    while (1)
    {
        unsigned short buttons = nextFrame();
        unsigned short pressed = buttons & ~held & mask;
        if (pressed) return pressed;
        held = buttons;
    }
}

static void heading(const Trip *trip, const char *title)
{
    char money[] = "$00";
    unsigned short cash = gameTripMoney(trip->events);
    money[1] += cash / 10;
    money[2] += cash % 10;
    panelClear();
    label(1, 0, title, GOLD);
    label(30, 0, money, PAPER);
    clockLabel(34, 0, trip->clock.minute, GOLD);
}

// TCMAIN.DAT portraits and story.c Say overrides (notably ST_31_OLD).
typedef struct { const char *name; unsigned short picture; } Speaker;
static const Speaker matt = {"Matt Stuvysunt", 7}, ben = {"Ben Riggley", 70},
    john = {"John Gludo", 83}, jim = {"Jim Danner", 129}, dan = {"Dan Stanford", 63},
    narrator = {"Matt Stuvysunt (Erz" AE "hler)", 125};

// Six lines per page. The dialogue below follows STORY_0D.TXT, using the
// panel's umlauts and spelling out glyphs missing from the HUD (ss, Ue...).
static void say(const Trip *trip, Speaker speaker, const char *text)
{
    while (*text)
    {
        heading(trip, speaker.name);
        for (unsigned short y = 2; y <= 7 && *text; ++y)
        {
            char line[39];
            unsigned short n = 0, space = 0;
            while (n < 38 && text[n])
            {
                if (text[n] == ' ') space = n;
                line[n] = text[n];
                ++n;
            }
            if (text[n] && text[n] != ' ' && space) n = space;
            line[n] = 0;
            label(1, y, line, PAPER);
            text += n;
            while (*text == ' ') ++text;
        }
        if (speaker.picture)
        {
            label(1, 9, "A Weiter", GOLD);
            panelPortrait(speaker.picture, HINT_SPEAK);
            panelShow();
        }
        else panelMenu(MENU_WALK, "A Weiter");
        press(PAD_A | PAD_START);
    }
}

static int choose(const Trip *trip, Speaker title, const char *const *items,
                  int count, int cursor, int wait, unsigned short hints)
{
    while (1)
    {
        heading(trip, title.name);
        for (int i = 0; i < count; ++i)
        {
            if (cursor == i) label(1, i + 2, ">", GOLD);
            label(3, i + 2, items[i], cursor == i ? GOLD : PAPER);
        }
        if (title.picture)
        {
            label(1, 9, hints == HINT_REPLY ? "A Antworten    B Abbruch" : "A Fahren    B Doch nicht", GOLD);
            panelPortrait(title.picture, hints);
            panelShow();
        }
        else panelMenu(MENU_WALK, wait ? "A Gehen  C Warten 1h  B Abbruch" : "A Gehen  B Abbruch");
        unsigned short key = press(PAD_UP | PAD_DOWN | PAD_A | PAD_START | PAD_B | (wait ? PAD_C : 0));
        if (key & PAD_B) return CANCEL;
        if (key & PAD_C) return WAIT_HOUR;
        if (key & (PAD_A | PAD_START)) return cursor;
        if (key & PAD_UP) cursor = cursor ? cursor - 1 : count - 1;
        else cursor = cursor + 1 == count ? 0 : cursor + 1;
    }
}

static int reply(const Trip *trip, const char *const *items, int count)
{
    return choose(trip, matt, items, count, 0, 0, HINT_REPLY);
}

// tcDoneHotelReception. Goldberg gets in without paying; a failed attempt
// locks out the bluff but unlocks the same two cab destinations.
static int reception(Trip *trip)
{
    static const char *const greeting[] = {
        "Ich habe ein Zimmer reserviert.", "Ich h" AE "tte gerne ein Zimmer.",
        "Wer leitet diesen Laden hier?", "Kennen Sie Winnetou?", "Wiedersehen."
    };
    static const char *const names[] = {
        "Matt Stuvysunt", "Mark Goldberg", "Arthur McLean", "Tom Martinson", "John Brixley"
    };
    if (gameTripMoney(trip->events) >= ROOM_PRICE)
    {
        say(trip, matt, "Ich h" AE "tte gerne ein Zimmer.");
        say(trip, ben, "Einen Moment bitte, ich hole gleich den Schl" UE "ssel...");
        trip->events |= GAME_PAID_ROOM;
        trip->hotel = 2;
    }
    else if (trip->hotel)
        say(trip, ben, "Es ist bei uns so " UE "blich, dass Sie die Miete f" UE "r 3 Tage im voraus bezahlen. "
            "Tut mir leid, aber ich kann Ihnen das Zimmer nicht umsonst geben.");
    else
    {
        int answer;
        do
        {
            answer = reply(trip, greeting, 5);
            if (answer == CANCEL) return CANCEL;
            if (answer == 2)
                say(trip, ben, "Dieses Hotel geh" OE "rt einem Oesterreicher namens Hannes Seifert. "
                    "Er hat dieses Hotel vor wenigen Monaten gekauft, nachdem unser vorheriger Besitzer gestorben ist. "
                    "Er ist jedoch derzeit in Norwegen, um die Reise der Wale zu beobachten.");
            if (answer == 3)
                say(trip, ben, "Seltsam. Inspektor Gludo war gestern hier und hat sich auch nach ihm erkundigt.");
        } while (answer == 2 || answer == 3);

        trip->clock.opening->hotel = answer + 1;
        trip->hotel = 1;
        if (answer == 0)
        {
            say(trip, ben, "Auf welchen Namen bitte?");
            int name = reply(trip, names, 5);
            if (name == CANCEL) return CANCEL;
            trip->clock.opening->name = name + 1;
            if (name == 1)
            {
                say(trip, ben, "Oh, Mr. Goldberg, tut mir leid, dass ich Sie nicht sofort erkannt habe. "
                    "Reservierung habe ich keine erhalten, aber das muss zweifelsohne unser Fehler sein. "
                    "Einen Moment bitte, ich bringe Ihnen gleich den Schl" UE "ssel Ihres Zimmers.");
                say(trip, matt, "Sieht so aus, als ob mich der Rezeptionist f" UE "r einen Million" AE "r oder so etwas h" AE "lt!");
                trip->hotel = 2;
            }
            else say(trip, ben, "Tut mir leid, aber auf diesen Namen wurde bei uns keine Reservierung vorgenommen. "
                "Aber wir haben noch Zimmer frei. Sie m" UE "ssten das Zimmer jedoch f" UE "r 3 Tage im voraus bezahlen.");
        }
        if (answer == 1)
            say(trip, ben, "Einen Moment... ja, da ist noch etwas frei. Die Preise haben Sie ja gesehen. "
                "Das Zimmer w" AE "re f" UE "r 3 Tage im voraus zu bezahlen.");
        if (answer != 4 && trip->hotel == 1)
        {
            say(trip, matt, "Ich habe im Moment kein Geld bei mir, da es mir gestohlen wurde.");
            say(trip, ben, "Umsonst kann ich Ihnen das Zimmer leider nicht geben. Aber gehen Sie zur Polizeistation "
                "in der Watling Street, und erstatten Sie dort Anzeige.");
        }
    }
    if (trip->hotel == 2)
        say(trip, matt, "Zimmer 8? - Gut. Den Weg zum Zimmer finde ich selbst. Wiedersehen.");
    if (!gameAdvance(&trip->clock, RECEPTION)) return CANCEL;
    if (trip->clock.opening->receptions < 65535) ++trip->clock.opening->receptions;
    return trip->hotel == 2 ? LONDON_ROOM : LONDON_HOLLAND;
}

static int callHome(Trip *trip)
{
    // ST_31: the prerequisite for FirstMeetingBriggs (event 91 -> 92).
    say(trip, narrator, "Home Sweet Home. In meinem Gem" UE "t breitete sich Frieden aus. Das sch" AE "bige Zimmer "
        "konnte meine gute Laune in keinster Weise beeintr" AE "chtigen, und so beschloss ich, den einzigen Menschen, "
        "den ich auf der ganzen Welt wirklich kannte, anzurufen.");
    say(trip, matt, "Hallo Mami.");
    say(trip, narrator, "W" UE "rde man nun dem Rest der Unterhaltung beiwohnen, k" AE "me man unweigerlich zu dem Schluss, "
        "ich sei infantil. Jedoch kann ich zu meiner Verteidigung sagen, dass mein Vater vorallem in meiner Kindheit "
        "nie sehr viel Zeit f" UE "r mich hatte und daraus eine tiefe Beziehung zu meiner Mutter resultierte, die sich "
        "teilweise auch in einer " AE "usserst verniedlichenden Sprache zeigte. Ausserdem war meine Mutter ein wahrer Schatz. "
        "Sie gab mir die Telefonnummer von einem alten Bekannten, den ich nat" UE "rlich sofort anrief, um ein Treffen zu "
        "vereinbaren. Mr. Briggs wollte in 15 Minuten im Fat Man's Pub, in der Holland Street sein.");
    return gameAdvance(&trip->clock, MAMI);
}

static int police(Trip *trip)
{
    static const char *const options[] = {
        "Ich m" OE "chte Anzeige erstatten.", "Gratuliere zum 50. Geburtstag!",
        "Ich m" OE "chte mich beschweren.", "Wiedersehen."
    };
    int answer = reply(trip, options, 4);
    if (answer == CANCEL) return 0;
    trip->clock.opening->gludo = answer + 1;
    if (!answer)
    {
        say(trip, john, "Einen Moment, ich hole nur schnell das Formular. OK, Sie k" OE "nnen anfangen - ich bin bereit.");
        say(trip, matt, "Mir wurde bei der Ankunft in London mein Geld gestohlen.");
        say(trip, john, "Nein, wie schrecklich! Ging ein grosser Betrag verloren?");
        say(trip, matt, "Nein, bloss etwa 50 Pfund f" UE "r mein Zimmer, Verpflegung, Kleidung - das Uebliche halt.");
        say(trip, john, "Oh, d" UE "rfte ich Ihnen im Namen der Gerechtigkeit 10 Pfund leihen?");
        trip->events |= GAME_LOAN;
    }
    else if (answer == 1) say(trip, john, "Sie sind wohl ein kleiner Spitzbube... RAUS hier!");
    else if (answer == 2) say(trip, john, "F" UE "r Beschwerden ist Mr. Red Stanson zust" AE "ndig. Wenden Sie sich bitte an ihn.");
    else say(trip, john, "Wiedersehen.");
    say(trip, matt, "Ha! Ha! Gludo hat gar nicht bemerkt, dass ich seine auf dem Schreibtisch liegende Polizeimarke "
        "eingesteckt habe. Wer weiss, wof" UE "r ich die noch brauchen werde...");
    trip->events |= GAME_BADGE;
    return gameAdvance(&trip->clock, POLICE);
}

static int danner(Trip *trip)
{
    static const char *const options[] = {
        "Mit wem bitte?", "Nicht, dass ich w" UE "sste.", "Sir Henry ist mein Onkel."
    };
    if (gameTripMoney(trip->events) < ROOM_PRICE)
    {
        say(trip, jim, "Entschuldigen Sie! Sie sehen jemandem, den ich kenne, sehr " AE "hnlich. "
            "Sind Sie zuf" AE "llig verwandt mit Sir Henry Of Yorkshire?");
        int answer = reply(trip, options, 3);
        if (answer == CANCEL) return 0;
        trip->clock.opening->danner = answer + 1;
        if (answer == 2)
            say(trip, jim, "Habe ich es doch gewusst! Meine Augen haben sich nicht geirrt. Wie geht es Sir Henry? "
                "- Sicher gut, nicht? Ach, wenn Sie w" UE "ssten, was wir alles gemeinsam erlebt haben... seltsam er hat mir "
                "nie von Ihnen erz" AE "hlt... naja, ich muss weiter. Richten Sie Ihrem Onkel meine besten Empfehlungen aus "
                "und... bevor ich es vergesse - hier haben Sie 20 Pfund. Ich schulde sie Ihrem Onkel - wenn Sie so nett "
                "w" AE "ren und sie ihm " UE "berbringen w" UE "rden. Also, hat mich gefreut, Sie kennenzulernen. Ich muss weiter. Sch" OE "nen Tag noch.");
        else
        {
            say(trip, jim, answer ? "Entschuldigen Sie - aber Sie sehen seinem Neffen sehr " AE "hnlich. Ich habe mich wohl geirrt."
                : "Sir Henry of Yorkshire. Aber entschuldigen Sie - ich muss mich wohl geirrt haben.");
            say(trip, jim, "Ich h" AE "tte es ja eigentlich wissen m" UE "ssen, dass ein Yorkshire nicht einfach 20 Pfund verliert. "
                "Gl" UE "cklicherweise habe ich mit meinen alten Augen genau erkannt, dass Ihnen das Geld aus der Tasche gefallen ist. "
                "Gehen Sie in Zukunft sorgsamer mit Ihrem Geld um, sonst stehen Sie noch irgendwann einmal mittellos auf der Strasse! "
                "Wer das Pfund nicht ehrt, ist den Schilling nicht wert! Einen sch" OE "nen Tag noch.");
        }
        say(trip, matt, "So kommt man zu Geld. Die 20 Pfund kann ich gut gebrauchen!");
        trip->events |= GAME_GIFT;
    }
    trip->events |= GAME_DANNER;
    return gameAdvance(&trip->clock, DANNER);
}

static int taxi(Trip *trip, int previous)
{
    // DoneTaxi lists newest relations first, including the departure point.
    static const unsigned char stops[] = {LONDON_CARS, LONDON_WATLING, LONDON_STATION, LONDON_HOLLAND};
    const char *items[5];
    int first = trip->hotel ? 0 : 2;
    if (!(trip->events & GAME_FREE_RIDE))
    {
        say(trip, matt, "Aehh ich m" OE "chte gerne ...");
        say(trip, dan, "Ueberraschung!!! mmh... Junger Mann, ich, Dan Stanford, habe die grosse Ehre Ihnen "
            "mitzuteilen, dass Sie der 1000000. Gast unseres Taxiunternehmens sind. Ja, nun staunen Sie und sperren "
            "Mund und Augen auf. Sie ahnen nicht, wie der Gewinn des ausgesetzten Preises Ihr Leben ver" AE "ndern wird. "
            "Und hier ist er: Ein Jahr Freifahrt in London mit unseren Taxis!");
        if (!gameAdvance(&trip->clock, FREE_TICKET)) return CANCEL;
        trip->events |= GAME_FREE_RIDE;
    }
    for (int i = first; i < 4; ++i) items[i - first] = londonName(stops[i]);
    items[4 - first] = "...doch nicht!";
    // DoneTaxi uses Bubble's default speaker, Matt.
    int choice = choose(trip, (Speaker){"Taxi", matt.picture}, items, 5 - first, trip->taxiIndex, 0, HINT_TAXI);
    if (choice == CANCEL || choice == 4 - first)
        say(trip, matt, "Entschuldigen Sie, aber ich wollte nur mal ein Taxi von innen sehen. Wiedersehen.");
    else
    {
        trip->taxiIndex = choice;
        previous = stops[first + choice];
    }
    if (!gameAdvance(&trip->clock, londonLocation(LONDON_TAXI)->minutes)) return CANCEL;
    openingVisit(trip->clock.opening, LONDON_TAXI);
    return previous;
}

static int walk(Trip *trip, int here)
{
    const LondonLocation *loc = londonLocation(here);
    const char *items[6]; // largest menu: Holland Street
    if (!loc->exitCount || loc->exitCount > 6) return CANCEL;
    for (int i = 0; i < loc->exitCount; ++i) items[i] = londonName(londonExit(here, i));
    int wait = loc->actions & LONDON_WAIT;
    int cursor = 0;
    while (1)
    {
        int choice = choose(trip, (Speaker){londonName(here), 0}, items, loc->exitCount, cursor, wait, 0);
        if (choice == CANCEL) return CANCEL;
        if (choice == WAIT_HOUR)
        {
            if (!gameAdvance(&trip->clock, 60)) return CANCEL;
            continue;
        }
        cursor = choice;
        int to = londonExit(here, cursor);
        if (londonCanGo(here, to, trip->clock.minute))
        {
            if (!gameAdvance(&trip->clock, loc->minutes)) return CANCEL;
            openingVisit(trip->clock.opening, here);
            return to;
        }
        say(trip, (Speaker){items[cursor], 0}, "Es ist geschlossen!");
    }
}

int travel(GameState *game)
{
    if (!gameValid(game) || (game->events & GAME_ACCEPTED)) return 0;
    static Opening pendingOpening; // Keep the visit counters off the 68000 stack.
    Trip trip = {.clock = *game};
    pendingOpening = (Opening){.rng = CAMPAIGN_INITIAL_RNG};
    trip.clock.opening = &pendingOpening;
    int previous = LONDON_STATION, here = LONDON_STATION;
    while (here != CANCEL)
    {
        if (here == LONDON_PUB && trip.hotel == 2)
        {
            if (!gamePub(&trip.clock, trip.events)) return 0;
            if (game->opening) *game->opening = pendingOpening;
            trip.clock.opening = game->opening;
            *game = trip.clock;
            return 1;
        }
        travelScene(here);
        if (here == LONDON_TAXI)
        {
            here = taxi(&trip, previous);
            continue;
        }
        if (here == LONDON_HOTEL && trip.hotel != 2)
        {
            here = reception(&trip);
            if (here != LONDON_ROOM) continue;
            travelScene(here);
            if (!callHome(&trip)) return 0;
        }
        if (here == LONDON_POLICE && !(trip.events & GAME_BADGE))
        {
            if (!police(&trip)) return 0;
            here = LONDON_WATLING;
            continue;
        }
        if (here == LONDON_CARS && (trip.events & GAME_BADGE) &&
            !(trip.events & GAME_DANNER) && !danner(&trip)) return 0;
        previous = here;
        here = walk(&trip, here);
    }
    return 0;
}

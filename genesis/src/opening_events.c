#include "opening_events.h"
#include "information.h"
#include "panel.h"
#include "random_game.h"
#include "travel.h"
#include "streets.h"

typedef struct {
    Campaign *campaign;
    NarrativeSink show;
    void *context;
    // Briggs has the longest exchange before a choice. Only ROM pointers
    // cross calls; no Campaign copy or replay of effects is needed for B.
    const NarrativeText *said[5];
    unsigned count;
} Exchange;

static uint8_t *reply(CampaignChoices *q, const NarrativeText *t)
{
    if (t == narrativeText("HOTEL_MATT_1")) return &q->hotel;
    if (t == narrativeText("HOTEL_MATT_2")) return &q->name;
    if (t == narrativeText("POLI_MATT_1")) return &q->gludo;
    if (t == narrativeText("DANNER_2")) return &q->danner;
    if (t == narrativeText("BRIGGS_MATT_3")) return &q->briggs;
    if (t == narrativeText("HOLY_MATT")) return &q->monastery;
    if (t == narrativeText("DEALER_MATT_1")) return &q->pooly;
    return 0;
}

static int display(void *context, const NarrativeEvent *e);

static int readLine(Exchange *x, const NarrativeEvent *e)
{
    unsigned line = x->count;
    int shown = 0;
    for (;;)
    {
        int answer;
        if (shown && x->show == display && (line < x->count || e->kind == NARRATIVE_SAY))
            answer = narrativeReread(line < x->count ? x->said[line] : e->text);
        else
            answer = line == x->count ? x->show(x->context, e) :
                x->show(x->context, &(NarrativeEvent){NARRATIVE_SAY, x->said[line], 0, 0});
        shown = 1;
        if (answer < 0)
        {
            if (line) --line;
            continue;
        }
        if (line < x->count) { ++line; continue; }
        if (e->kind == NARRATIVE_CHOICE)
        {
            uint8_t *record = reply(&x->campaign->choices, e->text);
            if (!record) return -1;
            if (answer >= e->text->choices) continue;
            *record = answer + 1;
            x->count = 0;
            return answer;
        }
        if (x->count < sizeof x->said / sizeof *x->said) x->said[x->count++] = e->text;
        return 0;
    }
}

static int handle(void *context, const NarrativeEvent *e)
{
    Exchange *x = context;
    if (e->text) return readLine(x, e);
    if (e->kind == NARRATIVE_PRESENT || e->kind == NARRATIVE_VISIT ||
        e->kind == NARRATIVE_PICTURE || e->kind == NARRATIVE_DONE)
    {
        x->count = 0;
        x->show(x->context, e);
    }
    campaignOpening(x->campaign, e);
    return 0;
}

static uint8_t draw(void *context) { return gameDraw(context, 255); }

unsigned short openingEvents(Campaign *c, unsigned short location,
                             NarrativeSink show, void *context)
{
    if (!c || !show || c->ending || c->phase != CAMPAIGN_LONDON || c->burglaries ||
        location >= LONDON_COUNT) return LONDON_NONE;
    const NarrativeScene *place = narrativeLocation(location);
    Exchange x = {.campaign = c, .show = show, .context = context};
    while (place && place->location >= 0)
    {
        // PlayStory never scans the interrupt itself. Scan each successor
        // afresh, even after a return to the same pub, taxi or hotel room.
        uint32_t scene = narrativeInterrupt(&c->history, place->id, place->location, draw, &c->rng);
        if (!scene) return place->location;
        // A valid first room departure excludes reception. Reject an
        // inconsistent import with the key but no room departure.
        if (scene == NARRATIVE_HOTEL && c->room == 2) return LONDON_NONE;
        show(context, &(NarrativeEvent){NARRATIVE_VISIT, 0, place->location, 0});
        NarrativeFacts facts = {c->wallet.money, c->room, c->identityCard,
                                c->loot[9634 - MARKET_LOOT] != 0};
        uint32_t next = narrativePlay(scene, &facts, handle, &x);
        if (next == NARRATIVE_NEW_GAME || c->ending) return LONDON_NONE;
        place = narrativeScene(next);
    }
    return LONDON_NONE;
}

static int display(void *context, const NarrativeEvent *e)
{
    // main.c has already shown all five Victoria pages before entering London.
    if (e->text && e->text == narrativeText("ST_30_OLD")) return 0;
    if (e->kind == NARRATIVE_VISIT)
    {
        if (e->value == 60) streetBackdrop(e->value);
        else travelScene(e->value);
    }
    if (e->kind == NARRATIVE_PICTURE) streetIllustration(e->value);
    if (e->kind == NARRATIVE_PRESENT) informationPresent(context, e->value);
    int answer = narrativePanel(0, e);
    // Reception and Gludo start with a choice. Give B somewhere to return
    // to even there, without letting the player walk past a locked scene.
    if (answer < 0 && (e->text == narrativeText("HOTEL_MATT_1") ||
                       e->text == narrativeText("POLI_MATT_1")))
    {
        unsigned held = padRead();
        panelClear();
        label(1, 0, e->text->speaker, GOLD);
        label(3, 4, "Noch keine Antwort gegeben.", PAPER);
        panelMenu(MENU_NORMAL, "A Antworten");
        for (;;)
        {
            unsigned pad = nextFrame();
            if (pad & ~held & (PAD_A | PAD_START)) break;
            held = pad;
        }
    }
    return answer;
}

unsigned short openingArrive(Campaign *c, unsigned short location)
{
    return openingEvents(c, location, display, c);
}

int openingPlan(const Campaign *c)
{
    if (!c || c->ending || c->phase != CAMPAIGN_LONDON) return 0;
    // A pre-credits import cannot skip Pooly's visit and the credits.
    if (!c->burglaries && c->choices.briggs == 1 &&
        (!narrativeCount(&c->history, 31457280UL) || !narrativeCount(&c->history, 46399488UL)))
    {
        narrativeRead("NO_PLAN");
        return 0;
    }
    for (unsigned i = 0; i < sizeof c->buildings / sizeof *c->buildings; ++i)
        if (c->buildings[i].has)
        {
            if (c->shop.owned.cars) return 1;
            narrativeRead("NO_CAR_FOR_PLAN");
            return 0;
        }
    narrativeRead("NO_PLAN");
    return 0;
}

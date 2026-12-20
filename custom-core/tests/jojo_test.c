/* Tests of the JoJo trainers (cc/jojo.h): the table's structure and the roll. Expected values of the roll are literals printed by
 * tools/golden_jojo.py (an independent copy written apart from the C code). */
#include <string.h>

#include "cc/jojo.h"
#include "cc/scheduler.h"
#include "check.h"

static const int SEQ[8][12] = {
    {14, 4, 14, 9, 1, 30, 14, 4, 13, 41, 20, 24},
    {5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5},
    {14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14},
    {0, 12, 25, 99, 0, 12, 25, 99, 0, 12, 25, 99},
    {18, 23, 26, 2, 21, 8, 23, 14, 14, 14, 14, 14},   /* the biomes only the second batch of characters has (Wasteland twice: Hol Horse and Diego), then the crowded Desert */
    {31, 15, 31, 8, 30, 8, 30, 15, 31, 22, 30, 22},   /* the third batch: Ghiaccio's two biomes (Snowy Forest is one of his more_biomes), the Beach, the Slum, the Ruins */
    {17, 22, 6, 11, 12, 28, 16, 22, 22, 6, 17, 16},   /* the fifth batch's biomes (the Ruins twice: Jonathan and Speedwagon) */
    {40, 3, 40, 8, 40, 8, 3, 40, 27, 40, 0, 40},      /* Howler's Island, between Tall Grass and Jungle (nobody until Cioccolata & Secco and Oingo & Boingo), Town (nobody) and the Beach */
};
static const struct { uint64_t seed; int seq; int want[12]; uint64_t state; } GOLDEN[] = {
    {0x0ULL, 0, {27, -1, 22, 13, -1, -1, -1, 53, -1, -1, -1, -1}, 0X2DC6E5E736F71B91ULL},
    {0x0ULL, 1, {38, -1, 6, 55, -1, -1, -1, -1, -1, -1, -1, -1}, 0X9DD39E61BD58BED4ULL},
    {0x0ULL, 2, {27, -1, 22, 28, -1, -1, -1, -1, -1, -1, -1, -1}, 0X9DD39E61BD58BED4ULL},
    {0x0ULL, 3, {-1, 65, -1, -1, -1, 44, 39, -1, -1, -1, -1, -1}, 0X9DD39E61BD58BED4ULL},
    {0x0ULL, 4, {74, -1, 30, 33, -1, -1, -1, 27, -1, -1, -1, -1}, 0X2DC6E5E736F71B91ULL},
    {0x0ULL, 5, {71, -1, 34, 24, -1, -1, -1, -1, -1, 41, -1, -1}, 0XF157F27438622367ULL},
    {0x0ULL, 6, {56, -1, 5, 43, -1, -1, -1, 41, -1, -1, -1, -1}, 0X2DC6E5E736F71B91ULL},
    {0x0ULL, 7, {60, -1, 47, 24, -1, -1, -1, -1, -1, -1, -1, -1}, 0X787A0B8E3B383313ULL},
    {0x1ULL, 0, {-1, -1, -1, 13, 59, -1, 22, -1, -1, -1, -1, -1}, 0X8F8F6C2DB7AC9F7BULL},
    {0x1ULL, 1, {-1, -1, -1, 38, 6, -1, 55, -1, -1, -1, -1, -1}, 0X787A0B8E3B383312ULL},
    {0x1ULL, 2, {-1, -1, -1, 27, 22, -1, 28, -1, -1, -1, -1, -1}, 0X787A0B8E3B383312ULL},
    {0x1ULL, 3, {-1, -1, -1, -1, -1, -1, 39, -1, -1, 44, -1, -1}, 0X9DD39E61BD58BED3ULL},
    {0x1ULL, 4, {-1, -1, -1, 33, 23, -1, 21, -1, -1, -1, -1, -1}, 0X8F8F6C2DB7AC9F7BULL},
    {0x1ULL, 5, {-1, -1, -1, 24, 10, -1, 26, -1, -1, -1, -1, -1}, 0X8F8F6C2DB7AC9F7BULL},
    {0x1ULL, 6, {-1, -1, -1, 43, 44, -1, 46, -1, -1, -1, -1, -1}, 0XF157F27438622366ULL},
    {0x1ULL, 7, {-1, -1, -1, 24, 47, -1, 48, -1, -1, -1, -1, -1}, 0XF157F27438622366ULL},
    {0x12d687ULL, 0, {-1, 53, 22, -1, 31, -1, -1, -1, -1, 16, 17, 20}, 0X6A35D95A359A4640ULL},
    {0x12d687ULL, 1, {-1, 6, 55, -1, 38, -1, -1, -1, -1, -1, -1, -1}, 0X3C0B181B3CB16D6EULL},
    {0x12d687ULL, 2, {-1, 22, 28, -1, 27, -1, -1, -1, -1, -1, -1, -1}, 0X3C0B181B3CB16D6EULL},
    {0x12d687ULL, 3, {-1, -1, 39, -1, -1, 65, -1, -1, -1, -1, -1, -1}, 0XFF9C24A83E1C7544ULL},
    {0x12d687ULL, 4, {-1, 29, 30, -1, 23, -1, -1, -1, -1, 28, 27, 22}, 0X6A35D95A359A4640ULL},
    {0x12d687ULL, 5, {-1, 34, 71, -1, 26, -1, -1, -1, -1, -1, -1, 75}, 0XF157F274387055ECULL},
    {0x12d687ULL, 6, {-1, 37, 5, -1, 44, -1, -1, -1, -1, 72, 56, 46}, 0X6A35D95A359A4640ULL},
    {0x12d687ULL, 7, {-1, 70, 60, -1, 47, -1, -1, -1, -1, -1, -1, -1}, 0X16B18547BA90E1ADULL},
    {0xdeadbeefcafef00dULL, 0, {28, 53, -1, -1, -1, 35, -1, -1, -1, 16, 14, -1}, 0X169209F1FCA3E7B1ULL},
    {0xdeadbeefcafef00dULL, 1, {55, 38, -1, -1, -1, 6, -1, -1, -1, -1, -1, -1}, 0X24D63C2602500709ULL},
    {0xdeadbeefcafef00dULL, 2, {28, 27, -1, -1, -1, 22, -1, -1, -1, -1, -1, -1}, 0X24D63C2602500709ULL},
    {0xdeadbeefcafef00dULL, 3, {-1, 65, 39, -1, -1, -1, -1, -1, -1, -1, -1, -1}, 0X4A2FCEF9847092CAULL},
    {0xdeadbeefcafef00dULL, 4, {77, 29, -1, -1, -1, 24, -1, -1, -1, 28, 22, -1}, 0X169209F1FCA3E7B1ULL},
    {0xdeadbeefcafef00dULL, 5, {71, 34, -1, -1, -1, -1, 35, -1, -1, -1, -1, -1}, 0XFF7CA952802F7B48ULL},
    {0xdeadbeefcafef00dULL, 6, {56, 75, -1, -1, -1, 45, -1, -1, -1, 72, 40, -1}, 0X169209F1FCA3E7B1ULL},
    {0xdeadbeefcafef00dULL, 7, {60, 70, -1, -1, -1, 24, -1, -1, -1, 47, -1, -1}, 0X3BEB9CC57EC47372ULL},
};
static const struct { uint64_t seed; int want[12]; uint64_t state; } GOLDEN_SMALL[] = {
    {0, {1, -1, 0, 2, -1, -1, -1, -1, -1, -1, -1, -1}, 0XDA4291D4BBEDB6FEULL},
    {1, {-1, -1, -1, 1, 0, -1, 2, -1, -1, -1, -1, -1}, 0XB4E8FF0139CD2B3CULL},
    {2, {0, -1, 1, 2, -1, -1, -1, -1, -1, -1, 3, -1}, 0XDA4291D4BBEDB700ULL},
    {3, {-1, 0, 1, 2, -1, -1, -1, -1, -1, -1, -1, -1}, 0XDA4291D4BBEDB6FFULL},
    {4, {-1, -1, -1, 0, -1, 2, 1, -1, -1, -1, 3, -1}, 0XB4E8FF0139CD2B41ULL},
    {5, {1, -1, -1, -1, -1, -1, -1, 0, -1, -1, -1, 3}, 0X8F8F6C2DB7AC9F7FULL},
    {6, {-1, -1, 1, -1, 2, 0, -1, -1, -1, -1, 3, -1}, 0X16B18547BA82AF2EULL},
    {7, {2, 1, -1, -1, -1, -1, 0, -1, -1, -1, -1, -1}, 0XB4E8FF0139CD2B42ULL},
};

#define POOL_N 32
static const int POOL[POOL_N] = {14, 4, 9, 29, 7, 5, 10, 19, 1, 30, 24, 20, 13, 41, 18, 23, 26, 2, 21, 8, 15, 31, 22, 17, 6, 11, 12, 28, 16, 40, 3, 27};   /* the biomes some character is in */
#define N_CHARS 78
static const int BIOME_OF[N_CHARS] = {-1, 9, 4, 9, 29, 6, 5, 10, 19, 1, 30, -1, -1, 9, 20, 13, 41,
                                      20, 29, 18, 24, 23, 14, 21, 8, 13, 30, 14, 14, 23, 26, 1, 1, 2,
                                      15, 30, 8, 22, 5, 25,
                                      17, 22, 7, 11, 12, 28, 16,
                                      40, 3, 27, -1, 9, 19, 4, 2,
                                      5, 17, 13, 29,
                                      1, 40, 26, 26, 21, 10, 12, 7, 27,
                                      1, 6, 3, 31, 6, 13, 18,
                                      22, 11, 18};   /* ... DIO Over Heaven: never dealt in a biome (wave 195); Blackmore: the Lake; Tarkus & Bruford: the Graveyard; Akira: the Metropolis; Zeppeli: the Grass; Ringo: the Forest; Johngalli A.: the Power Plant; Lisa Lisa: the Dojo; Pet Shop: the Temple; the eighth batch (lorenzo 2026-12-06): Tamaki Damo the Plains (lorenzo 2026-12-08; was the Seabed) and Kenzou the Seabed, Dragona the Island, Joshu the Construction Site, Norisuke the Meadow, Mariah the Factory, Steven & Lucy the Badlands, Sports Maxx the Swamp, Old Joseph the Jungle; the ninth (lorenzo 2026-12-08): Yasuho the Fairy Cave, Mario Zucchero the Sea, Poco Loco the Tall Grass, Hot Pants the Snowy Forest, Fugo the Sea, Santana the Cave, Westwood the Volcano; the tenth (lorenzo 2026-12-19): Straizo the Ruins, Kei Nijimura the Mountain, Paco Laburantes the Volcano */

static int same(const cc_jojo_state *a, const cc_jojo_state *b) { return a->rng_state == b->rng_state && a->used == b->used && a->used_hi == b->used_hi && a->fights == b->fights; }

static void test_table(void)
{
    CHECK_EQ(cc_jojo_count, (unsigned)N_CHARS);
    unsigned pool = 0, passive = 0, members = 0, more = 0, doubles = 0, weather = 0;
    for (unsigned i = 0; i < cc_jojo_count && i < N_CHARS; i++) {
        const cc_jojo_char *c = &cc_jojo_chars[i];
        CHECK(c->id && c->id[0] && c->name && c->name[0] && c->line && c->line[0]);
        {   /* each page of the line ('$' starts a new one: the battle's dialogue box shows them one after another, A between) fits the box's two lines:
             * at most 96 bytes, none empty (the longest single page is Weather Report's, 91 bytes, as lorenzo wrote it) */
            const char *p = c->line;
            for (;;) {
                const char *d = strchr(p, '$');
                const size_t n = d ? (size_t)(d - p) : strlen(p);
                CHECK(n > 0 && n <= 96);
                if (!d) break;
                p = d + 1;
            }
        }
        CHECK_EQ(c->biome, BIOME_OF[i]);
        CHECK(c->n_members >= 1 && c->n_members <= CC_JOJO_MAX_MEMBERS);
        if (c->biome >= 0) pool++;
        CHECK(c->n_more_biomes <= CC_JOJO_MAX_MORE_BIOMES);
        CHECK(c->biome >= 0 || c->n_more_biomes == 0);
        for (unsigned k = 0; k < c->n_more_biomes; k++) {
            CHECK(c->more_biomes[k] >= 0 && c->more_biomes[k] != c->biome);
            more++;
        }
        CHECK(c->doubles <= 1);
        CHECK(!c->doubles || c->n_members >= 2);   /* a double battle sends out two */
        doubles += c->doubles;
        CHECK(c->weather <= 9);   /* a WeatherType (NONE .. STRONG_WINDS) */
        if (c->weather) weather++;
        if (c->passive >= 0 || c->passive == CC_JOJO_PASSIVE_MADE_IN_HEAVEN || c->passive == CC_JOJO_PASSIVE_THE_WORLD || c->passive == CC_JOJO_PASSIVE_PERFECT_BEING
            || c->passive == CC_JOJO_PASSIVE_OVER_HEAVEN) passive++;
        CHECK((c->line2 != NULL) == (c->passive == CC_JOJO_PASSIVE_OVER_HEAVEN));   /* only DIO Over Heaven has a second line */
        if (c->line2) CHECK(c->line2[0] && strlen(c->line2) <= 96);
        for (unsigned j = 0; j < i; j++) CHECK(strcmp(c->id, cc_jojo_chars[j].id) != 0);
        for (unsigned m = 0; m < c->n_members; m++) {
            const cc_jojo_member *mm = &c->member[m];
            members++;
            CHECK(mm->species > 0);
            CHECK(mm->ability_slot <= 2);
            CHECK(mm->shiny <= 1);
            CHECK(mm->variant <= 2);
            CHECK(mm->shiny || mm->variant == 0);
            CHECK(mm->moves[0] > 0);
            for (int k = 0; k < 4; k++) {
                if (mm->moves[k] == 0) continue;
                for (int l = 0; l < k; l++) CHECK(mm->moves[k] != mm->moves[l]);
            }
            CHECK(mm->n_items <= CC_JOJO_MAX_ITEMS);
            for (unsigned k = 0; k < mm->n_items; k++) {
                CHECK(mm->items[k].key && mm->items[k].key[0]);
                CHECK(mm->items[k].stack >= 1);
            }
        }
    }
    CHECK_EQ(pool, 74u);       /* the Pillar Men are not in a biome pool */
    CHECK_EQ(passive, 4u);     /* Pucci, DIO, Kars and DIO Over Heaven */
    CHECK_EQ(members, 365u);   /* Koichi lost Arcanine (lorenzo 2026-11-22); Tooru's six; Okuyasu's six; the fifth batch's 31 (4+4+4+5+4+5+5); Howler's five; Cioccolata & Secco's six; Oingo & Boingo's six; DIO Over Heaven's six; Blackmore's four; Tarkus & Bruford's four; Akira's five; Zeppeli's five; Ringo's five, Johngalli A.'s four, Lisa Lisa's five, Pet Shop's three; Vanilla Ice's Gengar, Kakyoin's Cherubi and Shigechi's Exeggcute (lorenzo 2026-12-06); the eighth batch's 36 (3+5+4+4+4+4+4+4+4: Tamaki Damo lost Malamar, lorenzo 2026-12-13); the ninth's 29 (5+4+4+4+4+4+4); the tenth's 11 (3+4+4) */
    CHECK_EQ(more, 1u);        /* Ghiaccio's Snowy Forest */
    CHECK_EQ(doubles, 5u);     /* Prosciutto & Pesci, Cioccolata & Secco, Oingo & Boingo, Tarkus & Bruford, Steven & Lucy */
    CHECK_EQ(weather, 2u);     /* Howler's fog, Blackmore's rain */
    CHECK_EQ(cc_jojo_chars[47].weather, 6);   /* WeatherType FOG (lorenzo 2026-11-30) */
    {   /* Blackmore (lorenzo 2026-12-01): the Lake, rain for his fight (WeatherType RAIN), no shinies; Inteleon (Sniper), Sneasler (Poison Touch),
         * Mega Absol Z (Sharpness), Mega Greninja (Protean), two items each */
        const int b = cc_jojo_find("blackmore");
        CHECK_EQ(b, 51);
        const cc_jojo_char *c = &cc_jojo_chars[b];
        CHECK(c->biome == 9 && c->weather == 2 && c->passive == -1 && c->n_members == 4 && !c->doubles && !c->line2);
        CHECK(!strcmp(c->line, "My ability's name is Catch the Rainbow. The raindrops I touch, I can stabilize in the air."));
        static const int sp[4] = {818, 903, 359, 658}, form[4] = {0, 0, 2, 1}, slot[4] = {2, 2, 0, 0};
        static const char *const item[4][2] = {{"SCOPE_LENS", "ATTACK_TYPE_BOOSTER"}, {"MULTI_LENS", "BERRY"}, {"ATTACK_TYPE_BOOSTER", "REVIVER_SEED"},
                                               {"KINGS_ROCK", "ATTACK_TYPE_BOOSTER"}};
        for (int i = 0; i < 4; i++) {
            const cc_jojo_member *m = &c->member[i];
            CHECK(m->species == sp[i] && m->form == form[i] && m->ability_slot == slot[i] && !m->shiny && !m->nature && !m->shields && m->n_items == 2);
            CHECK(!strcmp(m->items[0].key, item[i][0]) && !strcmp(m->items[1].key, item[i][1]));
        }
        CHECK(c->member[0].items[1].arg == 10 && c->member[1].items[1].arg == 1 && c->member[2].items[0].arg == 7 && c->member[3].items[1].arg == 10);   /* Mystic Water, Lum Berry, Spell Tag, Mystic Water */
    }
    {   /* Tarkus & Bruford (lorenzo 2026-12-01): a double battle in the Graveyard, Tarkus's members even and Bruford's odd: G-Max Machamp (Guts, Facade and
         * a Flame Orb), Aegislash, Zamazenta and Zacian (both uncrowned); the line is two pages, "Lord Dio..." first; no shinies */
        const int t = cc_jojo_find("tarkusbruford");
        CHECK_EQ(t, 52);
        const cc_jojo_char *c = &cc_jojo_chars[t];
        CHECK(c->biome == 19 && c->doubles == 1 && c->weather == 0 && c->passive == -1 && c->n_members == 4 && !c->line2);
        CHECK(!strcmp(c->name, "Tarkus & Bruford"));
        CHECK(!strcmp(c->line, "Lord Dio...$There is no greater honor than your giving us life and allowing us to fight this man!"));
        static const int sp[4] = {68, 681, 889, 888}, form[4] = {1, 0, 0, 0}, n_items[4] = {3, 2, 2, 3}, move0[4] = {263, 588, 334, 583};
        for (int i = 0; i < 4; i++) {
            const cc_jojo_member *m = &c->member[i];
            CHECK(m->species == sp[i] && m->form == form[i] && m->ability_slot == 0 && !m->shiny && !m->nature && !m->shields && m->n_items == n_items[i] && m->moves[0] == move0[i]);
        }
        CHECK(!strcmp(c->member[0].items[0].key, "SHELL_BELL") && c->member[0].items[0].stack == 2 && !strcmp(c->member[0].items[2].key, "FLAME_ORB"));
        CHECK(c->member[0].items[1].arg == 0 && c->member[3].items[2].arg == 1);   /* Sitrus Berry, Lum Berry */
        CHECK(c->member[1].items[0].arg == 8 && c->member[1].items[0].stack == 2 && c->member[1].items[1].arg == 7);   /* Metal Coat x2, Spell Tag */
        CHECK(c->member[2].items[1].arg == 1 && c->member[3].items[1].arg == 17);   /* Black Belt, Fairy Feather */
    }
    {   /* Akira Otoishi and Will A. Zeppeli (lorenzo 2026-12-02): five members each, single battles, no shinies, no natures; Akira's Raichu is Mega Y
         * (No Guard) and Toxtricity Amped, Luxray takes Guts and Pawmot Iron Fist (their third slot), Sinistcha Heatproof, Zeppeli's Lucario is Mega Z */
        static const struct { const char *id; int index, biome, sp[5], form[5], slot[5], n_items[5], item0arg[5]; } W[2] = {
            {"akira", 53, 4, {849, 405, 479, 807, 26}, {0, 0, 0, 0, 2}, {0, 2, 0, 0, 0}, {3, 2, 2, 3, 1}, {12, -1, 7, 1, 12}},
            {"zeppeli", 54, 2, {308, 1013, 637, 923, 448}, {0, 0, 0, 0, 2}, {0, 2, 0, 2, 0}, {3, 1, 1, 2, 2}, {1, 1, 9, 12, 1}},
        };
        for (int k = 0; k < 2; k++) {
            const int i = cc_jojo_find(W[k].id);
            CHECK_EQ(i, W[k].index);
            const cc_jojo_char *c = &cc_jojo_chars[i];
            CHECK(c->biome == W[k].biome && !c->doubles && !c->weather && c->passive == -1 && c->n_members == 5 && !c->line2);
            for (int m = 0; m < 5; m++) {
                const cc_jojo_member *p = &c->member[m];
                CHECK(p->species == W[k].sp[m] && p->form == W[k].form[m] && p->ability_slot == W[k].slot[m] && !p->shiny && !p->nature && !p->shields);
                CHECK(p->n_items == W[k].n_items[m] && p->items[0].arg == W[k].item0arg[m]);
            }
        }
        CHECK(!strcmp(cc_jojo_chars[53].line, "See this? The city's energy! It's all mine!"));
        CHECK(!strcmp(cc_jojo_chars[54].line, "The Ripple technique is the product of courage! A hymn to humanity is a hymn to courage!"));
        CHECK(cc_jojo_chars[54].member[3].moves[3] == 863);   /* Pawmot's Revival Blessing */
    }
    {   /* the ninth batch (lorenzo 2026-12-08, Hot Pants, Fugo, Santana and Westwood the same day): single battles, no natures, shields or passives; his shiny tier kept (Rotom 1); the G-Max
         * Hatterene and the Pom-Pom Oricorio as forms (no Max Mushroom: the form is set directly); Trish's Meloetta is now shiny tier 1 */
        static const struct { const char *id; int index, biome, n, sp[5], form[5], slot[5], shiny[5], n_items[5]; } W[10] = {
            {"yasuho", 68, 1, 5, {36, 479, 407, 858, 786}, {0, 0, 0, 1, 0}, {1, 0, 0, 0, 0}, {0, 1, 0, 0, 0}, {2, 2, 1, 1, 1}},
            {"mariozucchero", 69, 6, 4, {211, 426, 589, 352}, {0, 0, 0, 0}, {2, 1, 2, 2}, {0, 0, 0, 0}, {1, 2, 2, 1}},
            {"pocoloco", 70, 3, 4, {272, 556, 911, 741}, {0, 0, 0, 1}, {0, 2, 2, 0}, {0, 0, 0, 0}, {4, 4, 4, 5}},
            {"hotpants", 71, 31, 4, {683, 78, 282, 869}, {0, 0, 1, 9}, {2, 1, 0, 0}, {0, 0, 0, 0}, {2, 2, 3, 1}},
            {"fugo", 72, 6, 4, {979, 65, 110, 454}, {0, 1, 0, 0}, {2, 0, 0, 2}, {1, 0, 0, 0}, {2, 1, 1, 1}},
            {"santana", 73, 13, 4, {229, 472, 377, 477}, {1, 0, 0, 0}, {0, 2, 0, 0}, {0, 0, 0, 0}, {2, 2, 1, 1}},
            {"westwood", 74, 18, 4, {727, 853, 68, 774}, {0, 0, 0, 7}, {2, 2, 1, 0}, {0, 0, 0, 0}, {4, 2, 2, 1}},
            /* the tenth batch (lorenzo 2026-12-19): Indeedee is the Female form (1) */
            {"straizo", 75, 22, 3, {42, 308, 472}, {0, 0, 0}, {0, 0, 2}, {0, 0, 0}, {4, 1, 2}},
            {"keinijimura", 76, 11, 4, {967, 461, 478, 876}, {0, 0, 0, 1}, {2, 0, 2, 2}, {0, 0, 0, 0}, {3, 2, 4, 2}},
            {"pacolaburantes", 77, 18, 4, {560, 67, 828, 794}, {0, 0, 0, 0}, {2, 1, 2, 0}, {0, 0, 0, 0}, {3, 3, 3, 1}},
        };
        for (int k = 0; k < 10; k++) {
            const int i = cc_jojo_find(W[k].id);
            CHECK_EQ(i, W[k].index);
            const cc_jojo_char *c = &cc_jojo_chars[i];
            CHECK(c->biome == W[k].biome && !c->doubles && !c->weather && c->passive == -1 && c->n_members == W[k].n && !c->line2 && !c->n_more_biomes);
            for (int m = 0; m < W[k].n; m++) {
                const cc_jojo_member *p = &c->member[m];
                CHECK(p->species == W[k].sp[m] && p->form == W[k].form[m] && p->ability_slot == W[k].slot[m] && p->shiny == W[k].shiny[m] && !p->variant);
                CHECK(p->n_items == W[k].n_items[m] && !p->nature && !p->shields && !p->passive);
            }
        }
        CHECK(!strcmp(cc_jojo_chars[68].name, "Yasuho Hirose") && !strcmp(cc_jojo_chars[68].line, "There were 4... I'm sure of it, his balls..."));
        CHECK(!strcmp(cc_jojo_chars[69].line, "I'm the one doin' the talking here! I'm the one in control!"));
        CHECK(!strcmp(cc_jojo_chars[70].line, "I'm a one-in-five-billion lucky guy! UH! OHHH!"));
        CHECK(cc_jojo_chars[70].member[1].items[2].arg == 9);   /* Maractus's Starf Berry */
        CHECK(!strcmp(cc_jojo_chars[71].line, "Let's skip the chit-chat and get straight to the point. I will now hang you from this tree"));   /* ASCII apostrophe */
        CHECK(!strcmp(cc_jojo_chars[75].name, "Straizo") && !strcmp(cc_jojo_chars[75].line, "I, Straizo will show you no mercy!"));   /* ASCII "!": his paste had U+01C3 */
        CHECK(!strcmp(cc_jojo_chars[76].name, "Kei Nijimura") && !strcmp(cc_jojo_chars[76].line, "The Higashikata Family... that family has secrets..."));
        CHECK(!strcmp(cc_jojo_chars[77].name, "Paco Laburantes") && !strcmp(cc_jojo_chars[77].line, "The Hustle! Time to do your stuff!"));
        CHECK(cc_jojo_chars[75].member[0].items[3].arg == 0 && cc_jojo_chars[75].member[0].items[3].stack == 2);   /* Golbat's two Sitrus Berries */
        CHECK(cc_jojo_chars[76].member[3].form == 1 && cc_jojo_chars[76].member[3].species == 876);   /* Kei's Indeedee is the Female form */
        const cc_jojo_char *tr = &cc_jojo_chars[cc_jojo_find("trish")];
        CHECK(tr->member[0].species == 648 && tr->member[0].form == 1 && tr->member[0].shiny && !tr->member[0].variant);   /* Pirouette Meloetta, shiny tier 1 */
    }
    {   /* the eighth batch (lorenzo 2026-12-06): no natures, shields or passives; Steven & Lucy a double; his shiny tiers kept (Cofagrigus 3, Tangela 2,
         * the rest 1), Mega and G-Max forms as forms */
        static const struct { const char *id; int index, biome, doubles, n, sp[5], form[5], slot[5], shiny[5], variant[5]; } W[9] = {
            {"tamakidamo", 59, 1, 0, 3, {563, 73, 2089}, {0, 0, 0}, {0, 1, 0}, {1, 1, 0}, {2, 0, 0}},   /* Malamar removed (lorenzo 2026-12-13) */
            {"dragona", 60, 40, 0, 5, {870, 428, 419, 741, 254}, {0, 1, 0, 3, 1}, {2, 0, 2, 0, 0}, {0, 0, 0, 0, 0}, {0, 0, 0, 0, 0}},
            {"joshu", 61, 26, 0, 4, {601, 34, 860, 809}, {0, 0, 0, 1}, {2, 2, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}},
            {"norisuke", 62, 26, 0, 4, {763, 869, 842, 718}, {0, 0, 1, 2}, {1, 2, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}},
            {"mariah", 63, 21, 0, 4, {476, 462, 510, 758}, {0, 0, 0, 0}, {1, 1, 2, 0}, {0, 0, 1, 1}, {0, 0, 0, 0}},
            {"kenzou", 64, 10, 0, 4, {106, 302, 780, 384}, {0, 0, 1, 0}, {2, 2, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}},
            {"stevenlucy", 65, 12, 1, 4, {385, 115, 407, 379}, {0, 1, 0, 0}, {0, 0, 0, 0}, {1, 1, 0, 0}, {0, 0, 0, 0}},
            {"sportsmaxx", 66, 7, 0, 4, {972, 354, 553, 94}, {0, 1, 0, 1}, {2, 0, 1, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}},
            {"oldjoseph", 67, 27, 0, 4, {901, 114, 479, 65}, {0, 0, 2, 1}, {0, 2, 0, 0}, {0, 1, 0, 0}, {0, 1, 0, 0}},
        };
        for (int k = 0; k < 9; k++) {
            const int i = cc_jojo_find(W[k].id);
            CHECK_EQ(i, W[k].index);
            const cc_jojo_char *c = &cc_jojo_chars[i];
            CHECK(c->biome == W[k].biome && c->doubles == W[k].doubles && !c->weather && c->passive == -1 && c->n_members == W[k].n && !c->line2 && !c->n_more_biomes);
            for (int m = 0; m < W[k].n; m++) {
                const cc_jojo_member *p = &c->member[m];
                CHECK(p->species == W[k].sp[m] && p->form == W[k].form[m] && p->ability_slot == W[k].slot[m] && p->shiny == W[k].shiny[m] && p->variant == W[k].variant[m]);
                CHECK(!p->nature && !p->shields && !p->passive);
            }
        }
        CHECK(!strcmp(cc_jojo_chars[65].name, "Steven & Lucy Steel") && !strcmp(cc_jojo_chars[67].name, "Old Joseph Joestar"));
        CHECK(!strcmp(cc_jojo_chars[67].line, "This is the third time I've been in a plane crash! Am I cursed?"));
        for (unsigned m = 0; m < cc_jojo_chars[59].n_members; m++) CHECK(cc_jojo_chars[59].member[m].species != 687);   /* Tamaki Damo has no Malamar (lorenzo 2026-12-13) */
        CHECK(cc_jojo_chars[65].member[0].species == 385 && cc_jojo_chars[65].member[0].n_items == 1 && !strcmp(cc_jojo_chars[65].member[0].items[0].key, "KINGS_ROCK"));   /* Lucy's Jirachi: King's Rock only, no Multi Lens (lorenzo 2026-12-13) */
        CHECK(!strcmp(cc_jojo_chars[65].member[3].items[1].key, "BASE_STAT_BOOSTER") && cc_jojo_chars[65].member[3].items[1].arg == 2 && cc_jojo_chars[65].member[3].items[1].stack == 3);   /* Iron x3 */
        CHECK(cc_jojo_chars[66].member[3].n_items == 3 && cc_jojo_chars[66].member[3].items[2].arg == 2);   /* Mega Gengar: Spell Tag, Poison Barb, Enigma Berry (Gengarite is the form) */
        /* lorenzo's changes to the earlier ones (2026-12-06) */
        const cc_jojo_char *na = &cc_jojo_chars[cc_jojo_find("narancia")], *di = &cc_jojo_chars[cc_jojo_find("diavolo")], *dio = &cc_jojo_chars[cc_jojo_find("dio")];
        CHECK(na->member[1].species == 380 && na->member[1].form == 0 && na->member[1].moves[0] == 296);   /* Latias with Mist Ball */
        CHECK(di->member[0].species == 983 && di->member[1].species == 487 && di->member[1].form == 1 && di->member[5].shiny && !di->member[5].variant);   /* Kingambit, Giratina-Origin, shiny Honchkrow */
        CHECK(dio->member[4].species == 483 && dio->member[4].form == 0);   /* Dialga, base form */
        const cc_jojo_char *ka = &cc_jojo_chars[cc_jojo_find("kakyoin")], *va = &cc_jojo_chars[cc_jojo_find("vanillaice")], *sh = &cc_jojo_chars[cc_jojo_find("shigechi")];
        CHECK(ka->n_members == 5 && ka->member[1].species == 302 && ka->member[1].form == 1 && ka->member[1].shiny && !ka->member[1].variant && ka->member[4].species == 420);
        CHECK(va->n_members == 5 && va->member[4].species == 94 && va->member[4].form == 2);   /* G-Max Gengar */
        CHECK(sh->n_members == 4 && sh->member[3].species == 102 && sh->member[3].shiny);
        CHECK(cc_jojo_chars[cc_jojo_find("jotaro")].member[4].species == 121 && cc_jojo_chars[cc_jojo_find("jotaro")].member[4].form == 1);   /* Mega Starmie */
        CHECK(cc_jojo_chars[cc_jojo_find("ff")].biome == 7 && cc_jojo_chars[cc_jojo_find("jolyne")].biome == 6);
    }
    {   /* the seventh batch (lorenzo 2026-12-02): single battles, no natures; the aces have shields, and three have a passive of their own
         * (cc_jojo_member.passive: Celebi Psychic Surge 227, Inteleon Super Luck 105, Articuno Snow Warning 117); Pet Shop's Articuno is sent last */
        static const struct { const char *id; int index, biome, n, sp[5], form[5], slot[5], shiny[5], variant[5], shields[5], passive[5]; } W[4] = {
            {"ringo", 55, 5, 5, {4080, 949, 692, 806, 251}, {0, 0, 0, 0, 0}, {0, 0, 0, 0, 0}, {0, 1, 1, 0, 1}, {0}, {0, 0, 0, 0, 1}, {0, 0, 0, 0, 227}},
            {"johngalli", 56, 17, 4, {707, 169, 230, 818}, {0, 0, 0, 1}, {0, 2, 1, 0}, {0}, {0}, {0, 0, 0, 2}, {0, 0, 0, 105}},
            {"lisalisa", 57, 13, 5, {573, 620, 637, 350, 2658}, {0}, {2, 1, 0, 0, 0}, {0, 0, 0, 0, 1}, {0}, {0, 0, 0, 0, 2}, {0}},
            {"petshop", 58, 29, 3, {398, 823, 144}, {1, 1, 0}, {0}, {0, 0, 1}, {0, 0, 1}, {0, 0, 1}, {0, 0, 117}},
        };
        unsigned own = 0;
        for (unsigned i = 0; i < cc_jojo_count; i++)
            for (unsigned m = 0; m < cc_jojo_chars[i].n_members; m++) own += cc_jojo_chars[i].member[m].passive != 0;
        CHECK_EQ(own, 3u);
        for (int k = 0; k < 4; k++) {
            const int i = cc_jojo_find(W[k].id);
            CHECK_EQ(i, W[k].index);
            const cc_jojo_char *c = &cc_jojo_chars[i];
            CHECK(c->biome == W[k].biome && !c->doubles && !c->weather && c->passive == -1 && c->n_members == W[k].n && !c->line2 && !c->n_more_biomes);
            for (int m = 0; m < W[k].n; m++) {
                const cc_jojo_member *p = &c->member[m];
                CHECK(p->species == W[k].sp[m] && p->form == W[k].form[m] && p->ability_slot == W[k].slot[m] && p->shiny == W[k].shiny[m] && p->variant == W[k].variant[m]);
                CHECK(!p->nature && p->shields == W[k].shields[m] && p->passive == W[k].passive[m]);
            }
        }
        CHECK(!strcmp(cc_jojo_chars[55].name, "Ringo Roadagain") && !strcmp(cc_jojo_chars[56].name, "Johngalli A.") && !strcmp(cc_jojo_chars[57].name, "Lisa Lisa") && !strcmp(cc_jojo_chars[58].name, "Pet Shop"));
        CHECK(!strcmp(cc_jojo_chars[55].line, "If we were to engage in a shootout, now... If, of course... You wouldn't be able to defeat me."));
        CHECK(!strcmp(cc_jojo_chars[56].line, "Target identified. Full body confirmed! Locked on the head!"));
        CHECK(!strcmp(cc_jojo_chars[57].line, "Hey, big guy, I don't like your face. I'm gonna have to hurt you."));
        CHECK(!strcmp(cc_jojo_chars[58].line, "..."));
        CHECK(cc_jojo_chars[55].member[0].moves[0] == 801 && cc_jojo_chars[55].member[0].items[0].stack == 2);   /* Shell Side Arm; Quick Claw x2 */
        CHECK(cc_jojo_chars[55].member[4].n_items == 3 && !strcmp(cc_jojo_chars[55].member[4].items[0].key, "REVIVER_SEED") && cc_jojo_chars[55].member[4].items[2].arg == 5);   /* Petaya */
        CHECK(cc_jojo_chars[56].member[3].items[0].stack == 1);   /* Scope Lens: upstream holds one */
        CHECK(cc_jojo_chars[57].member[2].moves[3] == 234);       /* Volcarona's Morning Sun (lorenzo 2026-12-02) */
        CHECK(cc_jojo_chars[58].member[2].items[0].arg == 14 && cc_jojo_chars[58].member[2].items[0].stack == 2);   /* Never-Melt Ice x2 */
    }
    const int gh = cc_jojo_find("ghiaccio"), pp = cc_jojo_find("prosciutto");
    CHECK_EQ(gh, 34);
    CHECK_EQ(pp, 35);
    CHECK_EQ(cc_jojo_find("tooru"), 38);
    CHECK(cc_jojo_in_biome(&cc_jojo_chars[38], 5) && cc_jojo_chars[38].n_members == 6);   /* Tooru: the Forest, six members */
    CHECK_EQ(cc_jojo_find("okuyasu"), 39);
    CHECK(cc_jojo_in_biome(&cc_jojo_chars[39], 25) && cc_jojo_chars[39].n_members == 6);   /* Okuyasu: Space, six members */
    CHECK_EQ(cc_jojo_find("jodio"), 36);
    CHECK_EQ(cc_jojo_find("hermes"), 40);
    CHECK_EQ(cc_jojo_find("gappy"), 46);
    CHECK_EQ(cc_jojo_find("howler"), 47);
    CHECK_EQ(cc_jojo_find("cioccolatasecco"), 48);
    CHECK_EQ(cc_jojo_find("oingoboingo"), 49);
    CHECK_EQ(cc_jojo_chars[49].doubles, 1);
    CHECK_EQ(cc_jojo_chars[49].biome, 27);
    {   /* lorenzo 2026-11-30: one of each brother on the field, so the members alternate Oingo (even) and Boingo (odd): Kecleon, Xatu, Zoroark, Smeargle,
         * Hisuian Electrode, Absol; no items given, none held */
        static const int order[6] = {352, 178, 571, 235, 6101, 359};
        for (int i = 0; i < 6; i++) CHECK(cc_jojo_chars[49].member[i].species == order[i] && cc_jojo_chars[49].member[i].n_items == 0);
    }
    CHECK_EQ(cc_jojo_chars[48].doubles, 1);
    {   /* natures (lorenzo 2026-11-29, 2026-11-30): Speedwagon's Obstagoon is Adamant (Nature 3, stored + 1), Cioccolata's Reuniclus Modest (Nature 15);
         * every other member keeps the ordinary one */
        unsigned named = 0;
        for (unsigned i = 0; i < cc_jojo_count; i++)
            for (unsigned m = 0; m < cc_jojo_chars[i].n_members; m++) {
                CHECK(cc_jojo_chars[i].member[m].nature <= 25);
                named += cc_jojo_chars[i].member[m].nature != 0;
            }
        CHECK_EQ(named, 4u);   /* + DIO Over Heaven's Yveltal (Naive) and Xerneas (Timid) */
        const int sw = cc_jojo_find("speedwagon");
        CHECK(sw >= 0 && cc_jojo_chars[sw].member[2].species == 862 && cc_jojo_chars[sw].member[2].nature == 4);
        CHECK(cc_jojo_chars[48].member[2].species == 579 && cc_jojo_chars[48].member[2].nature == 16);
    }
    CHECK_EQ(cc_jojo_find("jonathan"), 37);
    {   /* DIO Over Heaven (lorenzo 2026-11-30): the last row, never dealt, Over Heaven; Dialga (Origin), Ultra Necrozma (3 shields), shiny Naive
         * Yveltal, shiny Timid Xerneas, Giratina (Origin, 2 shields), Arceus (4 shields); the only shields of the table */
        const int d = cc_jojo_find("dioheaven");
        CHECK_EQ(d, 50);
        const cc_jojo_char *c = &cc_jojo_chars[d];
        CHECK(c->biome == -1 && c->passive == CC_JOJO_PASSIVE_OVER_HEAVEN && c->n_members == 6 && !c->doubles && c->line2);
        CHECK(!strcmp(c->line, "Something wrong? Is something chasing you? You look so terrified..."));
        CHECK(!strcmp(c->line2, "This is... The World Over Heaven. I, DIO, can arrive at any reality I wish!"));
        static const int sp[6] = {483, 800, 717, 716, 487, 493}, form[6] = {1, 3, 0, 0, 1, 0}, shields[6] = {0, 3, 0, 0, 2, 4};
        static const int shiny[6] = {0, 0, 1, 1, 0, 0}, nature[6] = {0, 0, 14 + 1, 10 + 1, 0, 0}, items[6] = {1, 0, 1, 1, 2, 1};
        for (int i = 0; i < 6; i++) {
            const cc_jojo_member *m = &c->member[i];
            CHECK(m->species == sp[i] && m->form == form[i] && m->shields == shields[i] && m->shiny == shiny[i] && m->variant == 0);
            CHECK(m->nature == nature[i] && m->n_items == items[i] && m->ability_slot == 0);
        }
        CHECK(!strcmp(c->member[0].items[0].key, "FORM_CHANGE_ITEM") && c->member[0].items[0].arg == 102);   /* Adamant Crystal */
        CHECK(!strcmp(c->member[4].items[0].key, "FORM_CHANGE_ITEM") && c->member[4].items[0].arg == 104);   /* Griseous Core */
        CHECK(!strcmp(c->member[4].items[1].key, "MINI_BLACK_HOLE") && !strcmp(c->member[5].items[0].key, "LUCKY_EGG"));
        CHECK(!strcmp(c->member[2].items[0].key, "GRIP_CLAW") && !strcmp(c->member[3].items[0].key, "LEFTOVERS"));
        unsigned all = 0;
        for (unsigned i = 0; i < cc_jojo_count; i++)
            for (unsigned m = 0; m < cc_jojo_chars[i].n_members; m++) all += cc_jojo_chars[i].member[m].shields;
        CHECK_EQ(all, 15u);   /* DIO Over Heaven's 9, then the seventh batch's aces (lorenzo 2026-12-02): Celebi 1, Inteleon 2, Greninja 2, Articuno 1 */
        cc_jojo_state s;   /* never dealt: no biome deals him, not even the End */
        cc_jojo_start(&s, 3);
        for (int b = -1; b < 60; b++) CHECK(cc_jojo_deal(&s, b) != d);
    }
    if (gh >= 0) {
        CHECK(cc_jojo_in_biome(&cc_jojo_chars[gh], 15) && cc_jojo_in_biome(&cc_jojo_chars[gh], 31));   /* Ice Cave and Snowy Forest */
        CHECK(!cc_jojo_in_biome(&cc_jojo_chars[gh], 0) && !cc_jojo_in_biome(&cc_jojo_chars[gh], -1));
    }
    if (pp >= 0) CHECK_EQ(cc_jojo_chars[pp].doubles, 1);
    CHECK(!cc_jojo_in_biome(&cc_jojo_chars[0], -1));   /* Kars: biome -1, in no pool */
    CHECK(!cc_jojo_in_biome(NULL, 15));
    /* in_biome on made-up characters: a character of no biome is in none, even with more_biomes; a negative biome matches nobody, even a
     * more_biomes slot holding it; only the first n_more_biomes slots count */
    cc_jojo_char odd[2];
    memset(odd, 0, sizeof odd);
    odd[0].biome = -1; odd[0].n_more_biomes = 1; odd[0].more_biomes[0] = 5;
    odd[1].biome = 7; odd[1].n_more_biomes = 1; odd[1].more_biomes[0] = -1; odd[1].more_biomes[1] = 0;
    CHECK(!cc_jojo_in_biome(&odd[0], 5) && !cc_jojo_in_biome(&odd[0], -1));
    CHECK(!cc_jojo_in_biome(&odd[1], -1) && cc_jojo_in_biome(&odd[1], 7) && !cc_jojo_in_biome(&odd[1], 0));
    for (unsigned seed = 0; seed < 50; seed++) {
        cc_jojo_state st;
        cc_jojo_start(&st, seed);
        CHECK_EQ(cc_jojo_roll_in(&st, odd, 2, 5), CC_JOJO_NONE);   /* the biome -1 character is never dealt */
    }
    CHECK_EQ(cc_jojo_find("kira"), 3);
    CHECK_EQ(cc_jojo_find("stroheim"), 16);
    CHECK_EQ(cc_jojo_find("caesar"), 17);
    CHECK_EQ(cc_jojo_find("giorno"), 33);
    CHECK_EQ(cc_jojo_find("kir"), CC_JOJO_NONE);
    CHECK_EQ(cc_jojo_find("kiraa"), CC_JOJO_NONE);
    CHECK_EQ(cc_jojo_find(NULL), CC_JOJO_NONE);
    CHECK_EQ(cc_jojo_chars[4].passive, CC_JOJO_PASSIVE_MADE_IN_HEAVEN);   /* Pucci: Made in Heaven (lorenzo, 2026-11-16) */
    CHECK_EQ(cc_jojo_chars[cc_jojo_find("dio")].passive, CC_JOJO_PASSIVE_THE_WORLD);   /* DIO: The World (lorenzo, 2026-11-16) */
    CHECK_EQ(cc_jojo_chars[cc_jojo_find("kars")].passive, CC_JOJO_PASSIVE_PERFECT_BEING);   /* Kars: Perfect Being (lorenzo, 2026-11-16) */
    /* a Ditto has only Transform */
    CHECK_EQ(cc_jojo_chars[0].member[1].species, 132);
    CHECK_EQ(cc_jojo_chars[0].member[1].moves[1], 0);
}

static void test_roll_table(void)
{
    for (unsigned g = 0; g < sizeof GOLDEN / sizeof *GOLDEN; g++) {
        cc_jojo_state s;
        cc_jojo_start(&s, GOLDEN[g].seed);
        for (int i = 0; i < 12; i++) CHECK_EQ(cc_jojo_roll(&s, SEQ[GOLDEN[g].seq][i]), GOLDEN[g].want[i]);
        CHECK(s.rng_state == GOLDEN[g].state);
        CHECK_STATUS(cc_jojo_validate(&s), CC_OK);
    }
}

static void test_roll_small(void)
{
    /* three characters of biome 7 and one of biome 5: the pick among several */
    cc_jojo_char t[4];
    memset(t, 0, sizeof t);
    t[0].biome = t[1].biome = t[2].biome = 7;
    t[3].biome = 5;
    for (unsigned g = 0; g < sizeof GOLDEN_SMALL / sizeof *GOLDEN_SMALL; g++) {
        cc_jojo_state s;
        cc_jojo_start(&s, GOLDEN_SMALL[g].seed);
        for (int i = 0; i < 12; i++) CHECK_EQ(cc_jojo_roll_in(&s, t, 4, i < 10 ? 7 : 5), GOLDEN_SMALL[g].want[i]);
        CHECK(s.rng_state == GOLDEN_SMALL[g].state);
    }
}

static void test_rules(void)
{
    /* no limit per run, but never the same character twice, never a Pillar Man, never outside the biome */
    unsigned runs_over_two = 0;
    unsigned long total = 0;
    for (unsigned seed = 0; seed < 4000; seed++) {
        cc_jojo_state s;
        cc_jojo_start(&s, seed * 7919u + 1);
        uint64_t seen[2] = {0, 0};   /* characters 0..63, 64..127 */
        unsigned dealt = 0;
        for (int w = 0; w < 60; w++) {
            const int biome = POOL[(w * 7 + (int)seed) % POOL_N];   /* the stride must be coprime with POOL_N: with 5 and a pool of 20 the walk visits only 4 biomes (3 was, until the 30th biome) */
            const int r = cc_jojo_roll(&s, biome);
            if (r == CC_JOJO_NONE) continue;
            CHECK(r >= 0 && r < N_CHARS);
            CHECK(cc_jojo_in_biome(&cc_jojo_chars[r], biome));
            CHECK(!(seen[r >> 6] >> (r & 63) & 1ull));
            CHECK(cc_jojo_chars[r].biome >= 0);
            seen[r >> 6] |= 1ull << (r & 63);
            dealt++;
        }
        CHECK(dealt <= 37);
        CHECK_EQ(s.fights, dealt);
        CHECK_EQ(s.used, seen[0]);
        CHECK_EQ(s.used_hi, seen[1]);
        total += dealt;
        if (dealt > 2) runs_over_two++;
    }
    /* with 60 eligible waves over the 20 pool biomes a run deals about 15 characters (an independent Python copy of this loop on tools/golden_jojo.py's roll: 15.18 with the 23 pool biomes of the third batch, 16.02 (64094 in all) with the 29 of the fifth, 16.16 (64654 in all, stride 7) with Howler's Island, 16.20 (64786) with Cioccolata & Secco's Tall Grass, 16.22 (64873) with Oingo & Boingo's Jungle, 17.16 (68658) with the eighth batch (lorenzo 2026-12-06: nine more in pool biomes, the band moved up by one, same width), 17.62 (70492) with the ninth, Fugo's Sea included, 17.70 (70805) with Santana's Cave, 17.78 (71109) with Westwood's Volcano, 17.86 (71447) with the tenth batch's Ruins, Mountain and Volcano, 17.55 (70188) with the seven biome moves of 2026-12-20, same pool of 32 biomes); the old cap of 2 is gone */
    CHECK(runs_over_two > 3950);
    CHECK(total > 4000ul * 16 && total < 4000ul * 18);

    /* the chance: a fresh state and one eligible wave in a biome with a character deals one about 30% of the time */
    unsigned deal = 0;
    for (unsigned seed = 0; seed < 20000; seed++) {
        cc_jojo_state s;
        cc_jojo_start(&s, seed);
        if (cc_jojo_roll(&s, 14) != CC_JOJO_NONE) deal++;
    }
    CHECK(deal > 5700 && deal < 6300);   /* 20000 * 0.30 = 6000, about 4.5 standard deviations either side (the independent copy: 5863) */

    /* nothing is drawn when nobody can be dealt: a biome with no character, a Pillar Man's biome */
    cc_jojo_state s, before;
    cc_jojo_start(&s, 99);
    before = s;
    CHECK_EQ(cc_jojo_roll(&s, 0), CC_JOJO_NONE);        /* Town: no character */
    CHECK_EQ(cc_jojo_roll(&s, 50), CC_JOJO_NONE);       /* the End: nobody (Space was empty until Okuyasu, Mountain and Badlands until Narciso and Mountain Tim,
                                                           Island until Howler, Tall Grass until Cioccolata & Secco, Jungle until Oingo & Boingo; the Pillar Men are in no pool) */
    CHECK_EQ(cc_jojo_roll(&s, 0), CC_JOJO_NONE);        /* Town: nobody */
    CHECK_EQ(cc_jojo_roll(&s, -1), CC_JOJO_NONE);
    CHECK(same(&s, &before));
    s.used = 3u << 5;                                    /* two characters dealt already: others still can be */
    s.fights = 2;
    unsigned more = 0;
    for (unsigned seed = 0; seed < 200; seed++) {
        cc_jojo_state t = s;
        t.rng_state = seed;
        if (cc_jojo_roll(&t, 14) == 22) more++;          /* Iggy is index 22 */
    }
    CHECK(more > 7 && more < 33);                        /* 30% of 200 seeds, a third of them Iggy (one of the three Desert characters since Gyro moved to the Lake): about 20, about 3 standard deviations either side; the independent copy: 25 */
}

static void test_validate(void)
{
    cc_jojo_state s;
    cc_jojo_start(&s, 5);
    CHECK_STATUS(cc_jojo_validate(&s), CC_OK);
    CHECK_STATUS(cc_jojo_validate(NULL), CC_E_NULL);
    s.used_hi = 1ull << (N_CHARS - 64);                  /* a character the table does not have */
    s.fights = 1;
    CHECK_STATUS(cc_jojo_validate(&s), CC_E_RANGE);
    s.used_hi = 0;
    s.used = 1;
    s.fights = 2;                                        /* count disagrees with the mask */
    CHECK_STATUS(cc_jojo_validate(&s), CC_E_CONSISTENCY);
    s.used = 7;
    s.fights = 3;                                        /* three characters are fine now */
    CHECK_STATUS(cc_jojo_validate(&s), CC_OK);
    /* an invalid state deals nobody and is left alone (one that would otherwise deal: some seed hits the 30%) */
    for (unsigned seed = 0; seed < 200; seed++) {
        cc_jojo_state bad, copy;
        cc_jojo_start(&bad, seed);
        bad.used_hi = 1ull << (N_CHARS - 64);
        bad.fights = 1;
        copy = bad;
        CHECK_EQ(cc_jojo_roll(&bad, 14), CC_JOJO_NONE);
        CHECK(same(&bad, &copy));
    }
    CHECK_EQ(cc_jojo_roll(NULL, 14), CC_JOJO_NONE);
    /* the stream is apart from the rematch stream: the same seed gives other numbers */
    cc_jojo_start(&s, 77);
    uint64_t other = 77;
    CHECK(s.rng_state != other);
    uint64_t a = s.rng_state;
    CHECK(cc_rng_v1_next(&a) != cc_rng_v1_next(&other));
}

static void test_wide_table(void)
{
    /* more than 32 characters: the mask is 64 bits, so a table of 40 in one biome is dealt completely, nobody twice */
    cc_jojo_char big[64];
    memset(big, 0, sizeof big);
    for (unsigned i = 0; i < 64; i++) big[i].biome = i < 40 ? 7 : 5;
    for (unsigned seed = 0; seed < 50; seed++) {
        cc_jojo_state s;
        cc_jojo_start(&s, seed);
        uint64_t seen = 0;
        unsigned dealt = 0;
        for (int w = 0; w < 2000 && dealt < 40; w++) {
            const int r = cc_jojo_roll_in(&s, big, 40, 7);
            if (r == CC_JOJO_NONE) continue;
            CHECK(r >= 0 && r < 40);
            CHECK(!(seen >> r & 1ull));
            seen |= 1ull << r;
            dealt++;
            CHECK_EQ(s.fights, dealt);
            CHECK(s.used == seen);
            CHECK_STATUS(cc_jojo_validate_in(&s, 40), CC_OK);
        }
        CHECK_EQ(dealt, 40u);
        CHECK(s.used == (1ull << 40) - 1);
        CHECK_EQ(cc_jojo_roll_in(&s, big, 40, 7), CC_JOJO_NONE);   /* everybody is dealt: nothing left, nothing drawn */
    }
    /* the pick reaches the characters of the high half (indexes 32..39) */
    unsigned high = 0;
    for (unsigned seed = 0; seed < 400; seed++) {
        cc_jojo_state s;
        cc_jojo_start(&s, seed);
        s.used = (1ull << 32) - 1;                            /* the low half is dealt already */
        s.fights = 32;
        const int r = cc_jojo_roll_in(&s, big, 40, 7);
        if (r != CC_JOJO_NONE) {
            CHECK(r >= 32 && r < 40);
            CHECK_EQ(s.fights, 33u);
            high++;
        }
    }
    CHECK(high > 50);
    /* the last slot, index 63, and the validation at the limits */
    cc_jojo_state s;
    cc_jojo_start(&s, 1);
    s.used = 1ull << 63;
    s.fights = 1;
    CHECK_STATUS(cc_jojo_validate_in(&s, 64), CC_OK);
    CHECK_STATUS(cc_jojo_validate_in(&s, 63), CC_E_RANGE);     /* a character a 63-character table does not have */
    CHECK_STATUS(cc_jojo_validate_in(&s, 129), CC_E_RANGE);    /* a table the mask cannot hold */
    CHECK_STATUS(cc_jojo_validate_in(&s, 40), CC_E_RANGE);
    s.used = 1ull << 40;
    CHECK_STATUS(cc_jojo_validate_in(&s, 40), CC_E_RANGE);     /* index 40 of a 40-character table */
    CHECK_STATUS(cc_jojo_validate_in(&s, 41), CC_OK);
    s.fights = 2;
    CHECK_STATUS(cc_jojo_validate_in(&s, 41), CC_E_CONSISTENCY);
    /* the second word: characters 64..127 */
    cc_jojo_start(&s, 3);
    s.used_hi = 1ull << 5;                               /* character 69 */
    s.fights = 1;
    CHECK_STATUS(cc_jojo_validate_in(&s, 69), CC_E_RANGE);     /* a 69-character table has no index 69 */
    CHECK_STATUS(cc_jojo_validate_in(&s, 64), CC_E_RANGE);     /* nor a 64-character one any of the second word */
    CHECK_STATUS(cc_jojo_validate_in(&s, 70), CC_OK);
    CHECK(cc_jojo_is_used(&s, 69) && !cc_jojo_is_used(&s, 5) && !cc_jojo_is_used(&s, 128) && !cc_jojo_is_used(&s, -1));
    s.fights = 2;
    CHECK_STATUS(cc_jojo_validate_in(&s, 70), CC_E_CONSISTENCY);   /* the second word's bits are counted */
    /* a table of 129 deals nobody and is left alone */
    cc_jojo_state c;
    cc_jojo_start(&c, 9);
    cc_jojo_state keep = c;
    cc_jojo_char huge[129];
    memset(huge, 0, sizeof huge);
    for (unsigned i = 0; i < 129; i++) huge[i].biome = 7;
    for (int i = 0; i < 50; i++) CHECK_EQ(cc_jojo_roll_in(&c, huge, 129, 7), CC_JOJO_NONE);
    CHECK(same(&c, &keep));
    /* a table of 128 deals every one of them, the second word included, each once */
    cc_jojo_start(&c, 9);
    for (unsigned i = 0; i < 128; i++) CHECK(cc_jojo_deal_in(&c, huge, 128, 7) != CC_JOJO_NONE);
    CHECK(c.used == ~0ull && c.used_hi == ~0ull && c.fights == 128);
    CHECK_EQ(cc_jojo_deal_in(&c, huge, 128, 7), CC_JOJO_NONE);
}

/* The chance is exactly 30 in 100: a character is dealt when the first draw of the stream (0..99) is below 30. Seeds are scanned for the draws
 * around the line (28..31) so a chance of 29 or 31 and a comparison off by one are all caught; the literal 30 is on purpose (a change of the
 * chance has to change this test and the goldens with it, tools/golden_jojo.py). */
static void test_chance_line(void)
{
    cc_jojo_char one[1];
    memset(one, 0, sizeof one);
    one[0].biome = 5;
    int hit[100] = {0};
    for (uint64_t seed = 0; seed < 4000; seed++) {
        cc_jojo_state s;
        cc_jojo_start(&s, seed);
        uint64_t probe = s.rng_state;
        unsigned d = cc_rng_v1_pick(&probe, 100);
        int r = cc_jojo_roll_in(&s, one, 1, 5);
        CHECK_EQ(r, d < 30 ? 0 : CC_JOJO_NONE);
        CHECK_EQ(s.fights, d < 30 ? 1 : 0);
        hit[d]++;
    }
    CHECK(hit[28] > 0 && hit[29] > 0 && hit[30] > 0 && hit[31] > 0);
}

/* cc_jojo_deal (a Bizarre run's trainer wave, lorenzo 2026-11-30): no chance draw, only the pick. Three characters of biome 7 and one of
 * biome 5: each deal is exactly one pick draw among the undealt ones (the stream is checked draw by draw against a probe), every deal of a
 * biome with someone left returns somebody, and once the biome is empty it returns CC_JOJO_NONE and draws nothing. */
static void test_deal(void)
{
    cc_jojo_char t[4];
    memset(t, 0, sizeof t);
    t[0].biome = t[1].biome = t[2].biome = 7;
    t[3].biome = 5;
    for (uint64_t seed = 0; seed < 500; seed++) {
        cc_jojo_state s;
        cc_jojo_start(&s, seed);
        uint64_t probe = s.rng_state;
        uint64_t seen = 0;
        for (int k = 0; k < 3; k++) {
            const unsigned left = 3u - (unsigned)k;
            unsigned pick = cc_rng_v1_pick(&probe, left);
            int want = -1;
            for (int i = 0; i < 3; i++) if (!(seen >> i & 1u) && pick-- == 0) { want = i; break; }
            const int r = cc_jojo_deal_in(&s, t, 4, 7);
            CHECK_EQ(r, want);
            CHECK(s.rng_state == probe);
            if (r >= 0) seen |= 1ull << r;
            CHECK_EQ(s.fights, (unsigned)(k + 1));
        }
        CHECK(seen == 7u && s.used == 7u);
        const uint64_t before = s.rng_state;
        CHECK_EQ(cc_jojo_deal_in(&s, t, 4, 7), CC_JOJO_NONE);   /* biome 7 is empty: nothing drawn */
        CHECK(s.rng_state == before);
        CHECK_EQ(cc_jojo_deal_in(&s, t, 4, 5), 3);               /* one left in biome 5: always dealt */
        CHECK_EQ(cc_jojo_deal_in(&s, t, 4, -1), CC_JOJO_NONE);
        CHECK_STATUS(cc_jojo_validate_in(&s, 4), CC_OK);
    }
    /* the real table: a biome with a character always deals one */
    cc_jojo_state s;
    cc_jojo_start(&s, 12345);
    const int b = cc_jojo_chars[cc_jojo_find("oingoboingo")].biome;   /* the Jungle */
    const int r = cc_jojo_deal(&s, b);
    CHECK(r >= 0 && cc_jojo_in_biome(&cc_jojo_chars[r], b));
}

int main(void)
{
    test_table();
    test_roll_table();
    test_roll_small();
    test_rules();
    test_validate();
    test_wide_table();
    test_chance_line();
    test_deal();
    return cc_summary("jojo_test");
}

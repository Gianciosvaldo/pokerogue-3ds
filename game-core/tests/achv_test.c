/* The custom achievements (gc/achv.h): spec tests. */
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "gc/achv.h"
#include "gc/gacha.h"
#include "gc/run.h"
#include "gc/system.h"
#include "pr/reward.h"
#include "pr/run.h"

static gc_system S;

static void fresh(void) { gc_system_init_defaults(&S); }

static int eval(gc_achv_new *o) { return gc_achv_evaluate(&S, "testrun", 1000, o); }

static int has_text(const uint8_t *buf, size_t n, const char *t)
{
    const size_t k = strlen(t);
    for (size_t i = 0; i + k <= n; i++)
        if (!memcmp(buf + i, t, k)) return 1;
    return 0;
}

static uint32_t vouchers(void) { return S.voucher_counts[0] + S.voucher_counts[1] + S.voucher_counts[2] + S.voucher_counts[3]; }

int main(void)
{
    /* every challenger gives its own achievement and one regular voucher, once */
    for (int j = 0; j < GC_JOJO_COUNT; j++) {
        fresh();
        gc_achv_jojo_won(&S, j, 7, false);
        gc_achv_new n;
        assert(eval(&n) >= 1);
        assert(gc_achv_unlocked(&S, gc_achv_jojo_id(j)));
        for (int k = 0; k < GC_JOJO_COUNT; k++) assert(gc_achv_unlocked(&S, gc_achv_jojo_id(k)) == (k == j));   /* only this one's */
        assert(S.voucher_counts[GC_VOUCHER_REGULAR] >= 1);
        const uint32_t before = vouchers();
        assert(eval(&n) == 0 && n.n == 0);            /* nothing twice */
        gc_achv_jojo_won(&S, j, 7, false);
        assert(eval(&n) == 0 && vouchers() == before); /* the same challenger again gives nothing new */
    }

    /* the ids of the "Defeat X": the first 17 by index, the second batch from GC_ACHV_JOJO2_FIRST; all distinct, all JoJo group, none out of range */
    {
        assert(GC_JOJO_COUNT == 78 && GC_JOJO_PACO == 77 && GC_JOJO_KEI == 76 && GC_JOJO_STRAIZO == 75 && GC_JOJO_WESTWOOD == 74 && GC_JOJO_SANTANA == 73 && GC_JOJO_FUGO == 72 && GC_JOJO_HOTPANTS == 71 && GC_JOJO_POCOLOCO == 70 && GC_JOJO_MARIOZUCCHERO == 69 && GC_JOJO_YASUHO == 68 && GC_JOJO_OLDJOSEPH == 67 && GC_JOJO_TAMAKIDAMO == 59 && GC_JOJO_PETSHOP == 58 && GC_JOJO_LISALISA == 57 && GC_JOJO_JOHNGALLI == 56 && GC_JOJO_RINGO == 55 && GC_JOJO_ZEPPELI == 54 && GC_JOJO_AKIRA == 53 && GC_JOJO_TARKUS == 52 && GC_JOJO_BLACKMORE == 51 && GC_JOJO_DIO_HEAVEN == 50 && GC_JOJO_HERMES == 40 && GC_JOJO_GAPPY == 46 && GC_JOJO_HOWLER == 47 && GC_JOJO_CIOCCOLATA == 48 && GC_JOJO_OINGO == 49 && GC_JOJO_CAESAR == 17 && GC_JOJO_GHIACCIO == 34 && GC_ACHV_FLAWLESS_FIRST + GC_JOJO_GHIACCIO + 2 == GC_ACHV_JOJO3_FIRST &&
               GC_ACHV_DARBY == GC_ACHV_JOJO3_FIRST - 2 && GC_ACHV_DARBY_REMATCH == GC_ACHV_JOJO3_FIRST - 1 && GC_ACHV_FLAWLESS_FIRST == GC_ACHV_TWENTY_FACES + 1 &&
               GC_ACHV_TWENTY_FACES == GC_ACHV_JOJO2_FIRST + 17 && GC_ACHV_JOBIN == GC_ACHV_JOJO3_FIRST + 2 * (GC_JOJO_OKUYASU - GC_JOJO_GHIACCIO) && GC_ACHV_JOBIN_PUNISH == GC_ACHV_JOBIN + 1 &&
               GC_ACHV_JOJO4_FIRST == GC_ACHV_JOBIN + 2 && GC_ACHV_JOJOLION == GC_ACHV_JOJO4_FIRST + 2 && GC_ACHV_JOJO5_FIRST == GC_ACHV_JOJOLION + 1 &&
               GC_ACHV_JOJO5_FIRST == 169 && GC_ACHV_PHANTOM_BLOOD == GC_ACHV_JOJO5_FIRST + 2 * (GC_JOJO_HOWLER - GC_JOJO_OKUYASU - 1) &&
               GC_ACHV_JOJO6_FIRST == GC_ACHV_PHANTOM_BLOOD + 1 && GC_ACHV_JOJOLANDS == GC_ACHV_JOJO6_FIRST + 2 * (GC_JOJO_OINGO - GC_JOJO_HOWLER) &&
               GC_ACHV_JOJO7_FIRST == GC_ACHV_JOJOLANDS + 1 && GC_ACHV_COUNT == GC_ACHV_JOJO7_FIRST + 2 * (GC_JOJO_COUNT - GC_JOJO_OINGO));
        assert(GC_ACHV_COUNT <= GC_ACHV_MAX && GC_ACHV_MAX == 432);
        /* the slots: ours below 192 are their own, upstream's 192..271 are never ours, ours from 192 on follow them up to the last of 512 */
        assert(gc_achv_slot(0) == 0 && gc_achv_slot(191) == 191 && gc_achv_slot(192) == 272 && gc_achv_slot(GC_ACHV_MAX - 1) == 511);
        for (int id = 0; id < GC_ACHV_MAX; id++) {
            const int s = gc_achv_slot(id);
            assert(s >= 0 && s < 512 && !(s >= GC_ACHV_UPSTREAM_FIRST && s < GC_ACHV_UPSTREAM_FIRST + GC_ACHV_UPSTREAM_SLOTS));
            assert(id == 0 || s > gc_achv_slot(id - 1));
        }
        assert(GC_ACHV_UPSTREAM_SLOTS >= 76 && GC_ACHV_CLASSIC_VICTORY == GC_ACHV_UPSTREAM_FIRST);
        assert(gc_achv_jojo_id(-1) == -1 && gc_achv_jojo_id(GC_JOJO_COUNT) == -1);
        for (int j = 0; j < GC_JOJO_COUNT; j++) {
            const int id = gc_achv_jojo_id(j);
            assert(id >= 0 && id < GC_ACHV_COUNT && gc_achv_defs[id].group == GC_ACHV_GROUP_JOJO);
            assert(id == (j < 17 ? j : j < 34 ? 100 + j - 17 : j < 39 ? 154 + 2 * (j - 34) : j < 40 ? 166 : j < 47 ? 169 + 2 * (j - 40) : j < 49 ? 184 + 2 * (j - 47) : 189 + 2 * (j - 49)));   /* 164, 165 are Jobin's, 168 JoJolion, 183 Phantom Blood */
            for (int k = 0; k < j; k++) assert(gc_achv_jojo_id(k) != id);
        }
        assert(!strcmp(gc_achv_defs[gc_achv_jojo_id(GC_JOJO_GIORNO)].desc, "Defeat Giorno Giovanna.") && !strcmp(gc_achv_defs[gc_achv_jojo_id(GC_JOJO_KARS)].desc, "Defeat Kars."));
        /* lorenzo's names (2026-11-18): each a title of its own, at most 63 characters (the achievement bar's 64-byte copy), no two the same */
        assert(!strcmp(gc_achv_defs[gc_achv_jojo_id(GC_JOJO_KARS)].name, "Eventually, He Stopped Thinking") && !strcmp(gc_achv_defs[gc_achv_flawless_id(GC_JOJO_GIORNO)].name, "Primo Mafioso"));
        for (int a = 0; a < GC_ACHV_COUNT; a++) {
            assert(gc_achv_defs[a].name[0] && strlen(gc_achv_defs[a].name) <= 63);
            for (int b = 0; b < a; b++) assert(strcmp(gc_achv_defs[a].name, gc_achv_defs[b].name) != 0);
        }
        assert(strstr(gc_achv_defs[26].desc, "78"));   /* Every Face names the number */
        /* lorenzo's titles for the seventh batch (2026-12-02) */
        assert(!strcmp(gc_achv_defs[gc_achv_jojo_id(GC_JOJO_RINGO)].name, "Welcome to the True Man's World") && !strcmp(gc_achv_defs[gc_achv_flawless_id(GC_JOJO_RINGO)].name, "Outdrew Mandom"));
        assert(!strcmp(gc_achv_defs[gc_achv_jojo_id(GC_JOJO_JOHNGALLI)].name, "Enemy Sniper Down!") && !strcmp(gc_achv_defs[gc_achv_flawless_id(GC_JOJO_JOHNGALLI)].name, "Dodged Every Ricochet"));
        assert(!strcmp(gc_achv_defs[gc_achv_jojo_id(GC_JOJO_LISALISA)].name, "A Masterpiece of the Ripple") && !strcmp(gc_achv_defs[gc_achv_flawless_id(GC_JOJO_LISALISA)].name, "Final Trial of Air Supplena Island"));
        assert(!strcmp(gc_achv_defs[gc_achv_jojo_id(GC_JOJO_PETSHOP)].name, "Past the Gatekeeper of DIO's Mansion") && !strcmp(gc_achv_defs[gc_achv_flawless_id(GC_JOJO_PETSHOP)].name, "Stray Over Falcon"));
        assert(gc_achv_jojo_id(GC_JOJO_RINGO) == 201 && gc_achv_flawless_id(GC_JOJO_PETSHOP) == 208);
        /* lorenzo's titles for the eighth batch (2026-12-06) */
        assert(!strcmp(gc_achv_defs[gc_achv_jojo_id(GC_JOJO_TAMAKIDAMO)].name, "Vitamin C Deficiency") && !strcmp(gc_achv_defs[gc_achv_flawless_id(GC_JOJO_TAMAKIDAMO)].name, "Not one Fingerprint"));
        assert(!strcmp(gc_achv_defs[gc_achv_jojo_id(GC_JOJO_MARIAH)].name, "Unplugged") && !strcmp(gc_achv_defs[gc_achv_flawless_id(GC_JOJO_MARIAH)].name, "Perfectly Grounded"));
        assert(!strcmp(gc_achv_defs[gc_achv_jojo_id(GC_JOJO_STEVENLUCY)].name, "Beyond the Horizon of Steel") && !strcmp(gc_achv_defs[gc_achv_flawless_id(GC_JOJO_STEVENLUCY)].name, "Unbroken on the Track"));
        assert(!strcmp(gc_achv_defs[gc_achv_jojo_id(GC_JOJO_OLDJOSEPH)].name, "Hermit's Last Snapshot") && !strcmp(gc_achv_defs[gc_achv_flawless_id(GC_JOJO_OLDJOSEPH)].name, "OH MY GOD!"));
        assert(gc_achv_jojo_id(GC_JOJO_TAMAKIDAMO) == 209 && gc_achv_flawless_id(GC_JOJO_OLDJOSEPH) == 226);
        /* the ninth batch (lorenzo 2026-12-08, his titles) */
        assert(!strcmp(gc_achv_defs[gc_achv_jojo_id(GC_JOJO_YASUHO)].name, "Signal Lost") && !strcmp(gc_achv_defs[gc_achv_flawless_id(GC_JOJO_YASUHO)].name, "Optimal Route"));
        assert(!strcmp(gc_achv_defs[gc_achv_jojo_id(GC_JOJO_MARIOZUCCHERO)].name, "Pressure Drop") && !strcmp(gc_achv_defs[gc_achv_flawless_id(GC_JOJO_MARIOZUCCHERO)].name, "Vocal Percussion"));
        assert(!strcmp(gc_achv_defs[gc_achv_jojo_id(GC_JOJO_POCOLOCO)].name, "Luck Runs Dry") && !strcmp(gc_achv_defs[gc_achv_flawless_id(GC_JOJO_POCOLOCO)].name, "Loaded Dice"));
        assert(!strcmp(gc_achv_defs[gc_achv_jojo_id(GC_JOJO_HOTPANTS)].name, "Penance Paid") && !strcmp(gc_achv_defs[gc_achv_flawless_id(GC_JOJO_HOTPANTS)].name, "Immaculate Victory"));
        assert(!strcmp(gc_achv_defs[gc_achv_jojo_id(GC_JOJO_FUGO)].name, "Cleared the Haze") && !strcmp(gc_achv_defs[gc_achv_flawless_id(GC_JOJO_FUGO)].name, "Zero Exposure"));
        assert(!strcmp(gc_achv_defs[gc_achv_jojo_id(GC_JOJO_SANTANA)].name, "Back to Stone") && !strcmp(gc_achv_defs[gc_achv_flawless_id(GC_JOJO_SANTANA)].name, "Top of the Food Chain"));
        assert(!strcmp(gc_achv_defs[gc_achv_jojo_id(GC_JOJO_WESTWOOD)].name, "Burned Up on Reentry") && !strcmp(gc_achv_defs[gc_achv_flawless_id(GC_JOJO_WESTWOOD)].name, "Every Bone Intact"));
        /* lorenzo's titles for the tenth batch (2026-12-19) */
        assert(!strcmp(gc_achv_defs[gc_achv_jojo_id(GC_JOJO_STRAIZO)].name, "Withered Before Dawn") && !strcmp(gc_achv_defs[gc_achv_flawless_id(GC_JOJO_STRAIZO)].name, "Sunlight, Unbroken"));
        assert(!strcmp(gc_achv_defs[gc_achv_jojo_id(GC_JOJO_KEI)].name, "Frost on the Threshold") && !strcmp(gc_achv_defs[gc_achv_flawless_id(GC_JOJO_KEI)].name, "Dismissed Without a Stain"));
        assert(!strcmp(gc_achv_defs[gc_achv_jojo_id(GC_JOJO_PACO)].name, "Empty Pockets, Sore Knuckles") && !strcmp(gc_achv_defs[gc_achv_flawless_id(GC_JOJO_PACO)].name, "Hands Off the Safe"));
        assert(gc_achv_jojo_id(GC_JOJO_YASUHO) == 227 && gc_achv_jojo_id(GC_JOJO_STRAIZO) == 241 && gc_achv_flawless_id(GC_JOJO_PACO) == 246 && GC_ACHV_COUNT == 247);
        /* lorenzo's titles for the third batch (2026-11-22) */
        assert(!strcmp(gc_achv_defs[gc_achv_jojo_id(GC_JOJO_GHIACCIO)].name, "It's Pronounced Venezia!") && !strcmp(gc_achv_defs[gc_achv_flawless_id(GC_JOJO_GHIACCIO)].name, "Absolute Zero Casualties"));
        assert(!strcmp(gc_achv_defs[gc_achv_jojo_id(GC_JOJO_PROSCIUTTO)].name, "Cut the Line, Beat the Heat") && !strcmp(gc_achv_defs[gc_achv_flawless_id(GC_JOJO_PROSCIUTTO)].name, "Not a Scratch, Not a Wrinkle"));
        assert(!strcmp(gc_achv_defs[gc_achv_jojo_id(GC_JOJO_JODIO)].name, "Weathered the November Storm") && !strcmp(gc_achv_defs[gc_achv_flawless_id(GC_JOJO_JODIO)].name, "Not a Drop, Not a Dime"));
        assert(!strcmp(gc_achv_defs[gc_achv_jojo_id(GC_JOJO_JONATHAN)].name, "Beyond the Sunlight Yellow Overdrive") && !strcmp(gc_achv_defs[gc_achv_flawless_id(GC_JOJO_JONATHAN)].name, "Unscathed by the Sunlight's Ripple"));
        assert(!strcmp(gc_achv_defs[gc_achv_jojo_id(GC_JOJO_JONATHAN)].desc, "Defeat Jonathan Joestar.") && !strcmp(gc_achv_defs[gc_achv_jojo_id(GC_JOJO_PROSCIUTTO)].desc, "Defeat Prosciutto & Pesci."));
        /* lorenzo's titles for the fifth batch (2026-11-29) */
        static const struct { int j; const char *defeat, *flawless, *desc; } B5[] = {
            {GC_JOJO_HERMES, "Double or Nothing", "Undivided Victory", "Defeat Hermes Costello."},
            {GC_JOJO_SPEEDWAGON, "Speedwagon Withdraws Coolly", "Even Speedwagon Is Afraid!", "Defeat Robert E. O. Speedwagon."},
            {GC_JOJO_FF, "Colony Collapse", "Not a Drop Spilled", "Defeat F.F."},
            {GC_JOJO_NARCISO, "Diving Too Deep", "Unbreakable Surface", "Defeat Narciso Anasui."},
            {GC_JOJO_MOUNTAINTIM, "End of the Rope", "Oh! Lonesome Victor", "Defeat Mountain Tim."},
            {GC_JOJO_TRISH, "Wannabe No More", "Too Tough to Soften", "Defeat Trish Una."},
            {GC_JOJO_GAPPY, "Equivalent Exchange", "Go Beyond Perfection", "Defeat Josuke \"Gappy\" Higashikata."},
        };
        for (size_t k = 0; k < sizeof B5 / sizeof B5[0]; k++)
            assert(!strcmp(gc_achv_defs[gc_achv_jojo_id(B5[k].j)].name, B5[k].defeat) && !strcmp(gc_achv_defs[gc_achv_flawless_id(B5[k].j)].name, B5[k].flawless) &&
                   !strcmp(gc_achv_defs[gc_achv_jojo_id(B5[k].j)].desc, B5[k].desc));
        assert(gc_achv_jojo_id(GC_JOJO_HERMES) == 169 && gc_achv_flawless_id(GC_JOJO_GAPPY) == 182);
        /* lorenzo's titles for Howler (2026-11-30): after the Phantom Blood set */
        assert(gc_achv_jojo_id(GC_JOJO_HOWLER) == 184 && gc_achv_flawless_id(GC_JOJO_HOWLER) == 185 &&
               !strcmp(gc_achv_defs[184].name, "Eclipse of an Empire") && !strcmp(gc_achv_defs[185].name, "All Howl, No Bite") && !strcmp(gc_achv_defs[184].desc, "Defeat Howler."));
        assert(gc_achv_jojo_id(GC_JOJO_CIOCCOLATA) == 186 && gc_achv_flawless_id(GC_JOJO_CIOCCOLATA) == 187 &&
               !strcmp(gc_achv_defs[186].name, "Good Boy, Bad Medicine") && !strcmp(gc_achv_defs[187].name, "No One Went Under") && !strcmp(gc_achv_defs[186].desc, "Defeat Cioccolata & Secco."));
        /* Oingo & Boingo (lorenzo's titles, 2026-11-29): after The JoJoLands set */
        assert(gc_achv_jojo_id(GC_JOJO_OINGO) == 189 && gc_achv_flawless_id(GC_JOJO_OINGO) == 190 &&
               !strcmp(gc_achv_defs[189].name, "100% Accurate!") && !strcmp(gc_achv_defs[190].name, "Defying the Prophecy") && !strcmp(gc_achv_defs[189].desc, "Defeat Oingo & Boingo."));
        assert(!strcmp(gc_achv_defs[GC_ACHV_PHANTOM_BLOOD].name, "Phantom Blood") && gc_achv_defs[GC_ACHV_PHANTOM_BLOOD].group == GC_ACHV_GROUP_JOJO);
        for (int j = GC_JOJO_GHIACCIO; j < GC_JOJO_COUNT; j++)   /* the pair: "Defeat X" then its "Flawless X" */
            assert(gc_achv_flawless_id(j) == gc_achv_jojo_id(j) + 1 && gc_achv_defs[gc_achv_jojo_id(j)].reward == gc_achv_defs[gc_achv_jojo_id(0)].reward &&
                   gc_achv_defs[gc_achv_flawless_id(j)].n == gc_achv_defs[gc_achv_flawless_id(0)].n);
    }

    /* "Flawless X": beating that challenger with none of the party fainted; a win with a faint is not one and a later clean win still is; the
     * ids are 118 + the table index; they pay two regular vouchers and are the only thing a clean win adds for that character */
    {
        assert(gc_achv_flawless_id(-1) == -1 && gc_achv_flawless_id(GC_JOJO_COUNT) == -1 && gc_achv_flawless_id(0) == 118 && gc_achv_flawless_id(33) == 151);
        assert(gc_achv_flawless_id(GC_JOJO_GHIACCIO) == 155 && gc_achv_flawless_id(GC_JOJO_JONATHAN) == 161 && gc_achv_jojo_id(GC_JOJO_JONATHAN) == 160);
        assert(gc_achv_jojo_id(GC_JOJO_TOORU) == 162 && gc_achv_flawless_id(GC_JOJO_TOORU) == 163 && !strcmp(gc_achv_defs[162].name, "Broke the Flow of Calamity") &&
               !strcmp(gc_achv_defs[163].name, "We Went Beyond the Logic of This World") && !strcmp(gc_achv_defs[162].desc, "Defeat Tooru."));
        assert(gc_achv_jojo_id(GC_JOJO_OKUYASU) == 166 && gc_achv_flawless_id(GC_JOJO_OKUYASU) == 167 && !strcmp(gc_achv_defs[166].name, "Not as Dumb as He Looks") &&
               !strcmp(gc_achv_defs[167].name, "He Couldn't Erase a Single Thing") && !strcmp(gc_achv_defs[166].desc, "Defeat Okuyasu Nijimura."));   /* after Jobin's 164, 165 */
        for (int j = 0; j < GC_JOJO_COUNT; j++) {
            const int id = gc_achv_flawless_id(j);
            const char *base = gc_achv_defs[gc_achv_jojo_id(j)].desc;   /* "Defeat X." */
            assert(gc_achv_defs[id].group == GC_ACHV_GROUP_JOJO && strncmp(gc_achv_defs[id].desc, base, strlen(base) - 1) == 0 &&
                   strstr(gc_achv_defs[id].desc, "without any of your Pokemon fainting"));   /* "Defeat X without ..." */
            fresh();
            gc_achv_jojo_won(&S, j, 3, false);
            eval(NULL);
            assert(gc_achv_unlocked(&S, gc_achv_jojo_id(j)) && !gc_achv_unlocked(&S, id));         /* beaten, but not flawless */
            const uint32_t before = vouchers();
            gc_achv_jojo_won(&S, j, 4, true);                                                      /* again, clean this time */
            eval(NULL);
            assert(gc_achv_unlocked(&S, id));
            assert(vouchers() == before + 2 + 1);                                                  /* two regular vouchers, and "Untouched" (a Plus one) */
            for (int k = 0; k < GC_JOJO_COUNT; k++) assert(gc_achv_unlocked(&S, gc_achv_flawless_id(k)) == (k == j));
            gc_achv_jojo_won(&S, j, 5, false);                                                     /* a later faint takes nothing away */
            eval(NULL);
            assert(gc_achv_unlocked(&S, id));
        }
        fresh();
        S.achv.jojo_clean_mask_x[0] = 0xFFFFC000u;                                                 /* bits of characters this build does not have (78..95, 96..127) */
        S.achv.jojo_clean_mask_x[1] = 0xFFFFFFFFu;
        eval(NULL);
        for (int j = 0; j < GC_JOJO_COUNT; j++) assert(!gc_achv_unlocked(&S, gc_achv_flawless_id(j)));
        fresh();
        S.achv.jojo_clean_mask = 0xFFFFFFFFu;                                                      /* a clean mask alone is not a beaten one, but the flag only asks the clean mask */
        S.achv.jojo_clean_mask_hi = 0xFFFFFFFFu;
        S.achv.jojo_clean_mask_x[0] = 0x3FFFu;                                                     /* 64..77: the eighth batch's last four, the ninth's seven and the tenth's three */
        eval(NULL);
        for (int j = 0; j < GC_JOJO_COUNT; j++) assert(gc_achv_unlocked(&S, gc_achv_flawless_id(j)));
    }

    /* the sets */
    /* `extra`: a member that is not a challenger: 1 D'Arby (his game or his fight), 2 Jobin (the beetle duel or his team); it is one more than `n` */
    static const struct { int id; int members[13]; int n; int extra; } SETS[] = {
        {17, {GC_JOJO_KARS, GC_JOJO_WAMUU, GC_JOJO_ESIDISI}, 3, 0},
        {18, {GC_JOJO_JOSEPH, GC_JOJO_KARS, GC_JOJO_WAMUU, GC_JOJO_ESIDISI, GC_JOJO_STROHEIM, GC_JOJO_CAESAR, GC_JOJO_LISALISA, GC_JOJO_SANTANA, GC_JOJO_STRAIZO}, 9, 0},
        {19, {GC_JOJO_JOTARO, GC_JOJO_DIO, GC_JOJO_POLNAREFF, GC_JOJO_KAKYOIN, GC_JOJO_AVDOL, GC_JOJO_VANILLAICE, GC_JOJO_HOLHORSE, GC_JOJO_IGGY, GC_JOJO_OINGO, GC_JOJO_PETSHOP, GC_JOJO_MARIAH, GC_JOJO_OLDJOSEPH}, 12, 1},
        {20, {GC_JOJO_KOICHI, GC_JOJO_KIRA, GC_JOJO_JOSUKE, GC_JOJO_ROHAN, GC_JOJO_SHIGECHI, GC_JOJO_OKUYASU, GC_JOJO_AKIRA}, 7, 0},
        {21, {GC_JOJO_DIAVOLO, GC_JOJO_MISTA, GC_JOJO_RISOTTO, GC_JOJO_GIORNO, GC_JOJO_BRUNO, GC_JOJO_ABBACCHIO, GC_JOJO_NARANCIA, GC_JOJO_GHIACCIO, GC_JOJO_PROSCIUTTO, GC_JOJO_TRISH, GC_JOJO_CIOCCOLATA, GC_JOJO_MARIOZUCCHERO, GC_JOJO_FUGO}, 13, 0},
        {22, {GC_JOJO_JOLYNE, GC_JOJO_PUCCI, GC_JOJO_WEATHER, GC_JOJO_HERMES, GC_JOJO_FF, GC_JOJO_NARCISO, GC_JOJO_JOHNGALLI, GC_JOJO_KENZOU, GC_JOJO_SPORTSMAXX, GC_JOJO_WESTWOOD}, 10, 0},
        {23, {GC_JOJO_VALENTINE, GC_JOJO_GYRO, GC_JOJO_JOHNNY, GC_JOJO_SANDMAN, GC_JOJO_DIEGO, GC_JOJO_MOUNTAINTIM, GC_JOJO_BLACKMORE, GC_JOJO_RINGO, GC_JOJO_STEVENLUCY, GC_JOJO_POCOLOCO, GC_JOJO_HOTPANTS}, 11, 0},
        {GC_ACHV_JOJOLION, {GC_JOJO_TOORU, GC_JOJO_GAPPY, GC_JOJO_TAMAKIDAMO, GC_JOJO_JOSHU, GC_JOJO_NORISUKE, GC_JOJO_YASUHO, GC_JOJO_KEI}, 7, 2},
        {GC_ACHV_PHANTOM_BLOOD, {GC_JOJO_JONATHAN, GC_JOJO_SPEEDWAGON, GC_JOJO_TARKUS, GC_JOJO_ZEPPELI}, 4, 0},
        {GC_ACHV_JOJOLANDS, {GC_JOJO_JODIO, GC_JOJO_HOWLER, GC_JOJO_DRAGONA, GC_JOJO_PACO}, 4, 0},
    };
    for (unsigned k = 0; k < sizeof SETS / sizeof SETS[0]; k++) {
        fresh();
        for (int i = 0; i < SETS[k].n; i++) {
            assert(!gc_achv_unlocked(&S, SETS[k].id));
            gc_achv_jojo_won(&S, SETS[k].members[i], 1, false);
            eval(NULL);
        }
        uint32_t h, n;
        if (SETS[k].extra) {
            /* the challengers alone are one short: the set also asks for D'Arby (Stardust Crusaders) or Jobin (JoJolion) */
            assert(!gc_achv_unlocked(&S, SETS[k].id));
            assert(gc_achv_progress_of(&S, SETS[k].id, &h, &n) && h == (uint32_t)SETS[k].n && n == (uint32_t)SETS[k].n + 1);
            if (SETS[k].extra == 1) gc_achv_darby_won(&S); else gc_achv_jobin_won(&S);
            eval(NULL);
        }
        assert(gc_achv_unlocked(&S, SETS[k].id));
        /* the progress line counts exactly the members, and a challenger outside the set adds nothing */
        assert(gc_achv_progress_of(&S, SETS[k].id, &h, &n) && h == (uint32_t)SETS[k].n + (SETS[k].extra != 0) && n == h);
    }

    /* D'Arby and Jobin in the Part sets (lorenzo 2026-11-23): either of his two ways of being beaten counts, once; the other's encounter adds nothing */
    {
        uint32_t h, n;
        const int stardust[12] = {GC_JOJO_JOTARO, GC_JOJO_DIO, GC_JOJO_POLNAREFF, GC_JOJO_KAKYOIN, GC_JOJO_AVDOL, GC_JOJO_VANILLAICE, GC_JOJO_HOLHORSE, GC_JOJO_IGGY, GC_JOJO_OINGO, GC_JOJO_PETSHOP,
                                  GC_JOJO_MARIAH, GC_JOJO_OLDJOSEPH};
        assert(!strcmp(gc_achv_defs[19].name, "Stardust Crusaders") && strstr(gc_achv_defs[19].desc, "D'Arby"));
        assert(!strcmp(gc_achv_defs[GC_ACHV_JOJOLION].name, "JoJolion") && strstr(gc_achv_defs[GC_ACHV_JOJOLION].desc, "Tooru") && strstr(gc_achv_defs[GC_ACHV_JOJOLION].desc, "Jobin"));
        assert(gc_achv_defs[GC_ACHV_JOJOLION].group == GC_ACHV_GROUP_JOJO && gc_achv_defs[GC_ACHV_JOJOLION].reward == gc_achv_defs[19].reward && gc_achv_defs[GC_ACHV_JOJOLION].arg == gc_achv_defs[19].arg);

        for (int way = 0; way < 2; way++) {   /* 0: the game (Gambler's Downfall), 1: the fight (Debt Paid in Full) */
            fresh();
            for (int i = 0; i < 12; i++) gc_achv_jojo_won(&S, stardust[i], 1, false);
            eval(NULL);
            assert(!gc_achv_unlocked(&S, 19) && gc_achv_progress_of(&S, 19, &h, &n) && h == 12 && n == 13);   /* the twelve alone are not enough (D'Arby is the thirteenth) */
            const uint32_t plus = S.voucher_counts[GC_VOUCHER_PLUS];
            if (way == 0) gc_achv_darby_won(&S); else gc_achv_darby_rematch_won(&S);
            eval(NULL);
            assert(gc_achv_unlocked(&S, 19) && gc_achv_progress_of(&S, 19, &h, &n) && h == 13 && n == 13);
            assert(S.voucher_counts[GC_VOUCHER_PLUS] == plus + 1);                                           /* its Plus voucher (D'Arby's own two are Regular) */
            const uint32_t plus2 = S.voucher_counts[GC_VOUCHER_PLUS];
            gc_achv_darby_won(&S);
            gc_achv_darby_rematch_won(&S);
            eval(NULL);
            assert(S.voucher_counts[GC_VOUCHER_PLUS] == plus2);                                              /* nothing twice */
        }
        /* D'Arby alone is one of eleven, both ways of beating him together still one; Jobin's wins add nothing to this set */
        fresh();
        gc_achv_darby_won(&S);
        gc_achv_darby_rematch_won(&S);
        gc_achv_jobin_won(&S);
        gc_achv_jobin_punish_won(&S);
        assert(gc_achv_progress_of(&S, 19, &h, &n) && h == 1 && n == 13);
        /* a profile that already has the set (with the eight, before D'Arby counted) keeps it */
        fresh();
        S.achievement_flags[19] = 1;
        eval(NULL);
        assert(gc_achv_unlocked(&S, 19));

        /* JoJolion: Tooru, Gappy, Tamaki Damo, Joshu, Norisuke (lorenzo 2026-12-06), Yasuho (2026-12-08), Kei Nijimura (2026-12-19) and Jobin, each way for Jobin; D'Arby and the other challengers add nothing */
        const int lion[7] = {GC_JOJO_TOORU, GC_JOJO_GAPPY, GC_JOJO_TAMAKIDAMO, GC_JOJO_JOSHU, GC_JOJO_NORISUKE, GC_JOJO_YASUHO, GC_JOJO_KEI};
        for (int way = 0; way < 2; way++) {   /* 0: the beetle duel, 1: his team after he caught the player cheating */
            fresh();
            for (int i = 0; i < 7; i++) {
                gc_achv_jojo_won(&S, lion[i], 1, false);
                eval(NULL);
                assert(!gc_achv_unlocked(&S, GC_ACHV_JOJOLION) && gc_achv_progress_of(&S, GC_ACHV_JOJOLION, &h, &n) && h == (uint32_t)i + 1 && n == 8);
            }
            const uint32_t plus = S.voucher_counts[GC_VOUCHER_PLUS];
            if (way == 0) gc_achv_jobin_won(&S); else gc_achv_jobin_punish_won(&S);
            eval(NULL);
            assert(gc_achv_unlocked(&S, GC_ACHV_JOJOLION) && gc_achv_progress_of(&S, GC_ACHV_JOJOLION, &h, &n) && h == 8 && n == 8);
            assert(S.voucher_counts[GC_VOUCHER_PLUS] == plus + 1);                                           /* its Plus voucher, once */
            gc_achv_jobin_won(&S);
            gc_achv_jobin_punish_won(&S);
            for (int i = 0; i < 7; i++) gc_achv_jojo_won(&S, lion[i], 2, false);
            eval(NULL);
            assert(S.voucher_counts[GC_VOUCHER_PLUS] == plus + 1);
        }
        /* the other order: Jobin first, then the challengers backwards; and Jobin alone, both ways, is one of eight */
        fresh();
        gc_achv_jobin_punish_won(&S);
        eval(NULL);
        assert(!gc_achv_unlocked(&S, GC_ACHV_JOJOLION) && gc_achv_progress_of(&S, GC_ACHV_JOJOLION, &h, &n) && h == 1 && n == 8);
        for (int i = 6; i > 0; i--) gc_achv_jojo_won(&S, lion[i], 1, false);
        eval(NULL);
        assert(!gc_achv_unlocked(&S, GC_ACHV_JOJOLION));
        gc_achv_jojo_won(&S, lion[0], 1, false);
        eval(NULL);
        assert(gc_achv_unlocked(&S, GC_ACHV_JOJOLION));
        fresh();
        gc_achv_jobin_won(&S);
        gc_achv_jobin_punish_won(&S);
        assert(gc_achv_progress_of(&S, GC_ACHV_JOJOLION, &h, &n) && h == 1 && n == 8);
        /* D'Arby, every other challenger and clean mask bits for the seven add nothing to it */
        fresh();
        gc_achv_darby_won(&S);
        for (int j = 0; j < GC_JOJO_COUNT; j++) {
            bool in = false;
            for (int i = 0; i < 7; i++) in = in || j == lion[i];
            if (!in) gc_achv_jojo_won(&S, j, 1, false);
        }
        assert(gc_achv_progress_of(&S, GC_ACHV_JOJOLION, &h, &n) && h == 0 && n == 8);
        S.achv.jojo_clean_mask_hi |= 1u << (GC_JOJO_TOORU - 32) | 1u << (GC_JOJO_GAPPY - 32) | 1u << (GC_JOJO_TAMAKIDAMO - 32) | 1u << (GC_JOJO_JOSHU - 32) | 1u << (GC_JOJO_NORISUKE - 32);
        S.achv.jojo_clean_mask_x[0] |= 1u << (GC_JOJO_YASUHO - 64) | 1u << (GC_JOJO_KEI - 64);
        assert(gc_achv_progress_of(&S, GC_ACHV_JOJOLION, &h, &n) && h == 0 && n == 8);
    }
    /* every Part set but the Pillar Men's: the six Parts hold every challenger of Parts 2..7 (the Pillar Men sit in Battle Tendency) with nobody
     * in two; Jodio, Howler, Dragona and Paco (Part 9) have The JoJoLands; Jonathan and Speedwagon (Part 1) have Phantom Blood and the Part 8 challengers JoJolion, which are not among 18..23 */
    {
        fresh();
        uint32_t total = 0;
        for (int id = 18; id <= 23; id++) {
            uint32_t h, n;
            assert(gc_achv_progress_of(&S, id, &h, &n) && h == 0);
            total += n;
        }
        assert(total == GC_JOJO_COUNT - 16 + 1);   /* every challenger but Jonathan, Speedwagon, Tarkus & Bruford, Zeppeli, Jodio, Howler, Dragona, Paco, Tooru, Gappy, Tamaki Damo, Joshu, Norisuke, Yasuho, Kei and DIO Over Heaven (no set), plus D'Arby in Stardust Crusaders */
        for (int j = 0; j < GC_JOJO_COUNT; j++) {   /* one challenger moves exactly one Part set's line (Jonathan and Jodio none) */
            fresh();
            gc_achv_jojo_won(&S, j, 1, false);
            int moved = 0;
            for (int id = 18; id <= 23; id++) {
                uint32_t h, n;
                assert(gc_achv_progress_of(&S, id, &h, &n));
                moved += h;
            }
            const bool p1 = j == GC_JOJO_JONATHAN || j == GC_JOJO_SPEEDWAGON || j == GC_JOJO_TARKUS || j == GC_JOJO_ZEPPELI, p8 = j == GC_JOJO_TOORU || j == GC_JOJO_GAPPY || j == GC_JOJO_TAMAKIDAMO || j == GC_JOJO_JOSHU || j == GC_JOJO_NORISUKE || j == GC_JOJO_YASUHO || j == GC_JOJO_KEI;
            assert(moved == (p1 || p8 || j == GC_JOJO_JODIO || j == GC_JOJO_HOWLER || j == GC_JOJO_DRAGONA || j == GC_JOJO_PACO || j == GC_JOJO_DIO_HEAVEN ? 0 : 1));   /* DIO Over Heaven: listed in Part 3, in no set */
            uint32_t jh, jn, ph, pn;
            assert(gc_achv_progress_of(&S, GC_ACHV_JOJOLION, &jh, &jn) && jh == (p8 ? 1u : 0u));   /* Tooru, Gappy, Tamaki Damo, Joshu, Norisuke, Yasuho and Kei move the JoJolion line only */
            assert(gc_achv_progress_of(&S, GC_ACHV_PHANTOM_BLOOD, &ph, &pn) && pn == 4 && ph == (p1 ? 1u : 0u));   /* Jonathan, Speedwagon, Tarkus & Bruford and Zeppeli the Phantom Blood one */
            const bool p9 = j == GC_JOJO_JODIO || j == GC_JOJO_HOWLER || j == GC_JOJO_DRAGONA || j == GC_JOJO_PACO;
            assert(gc_achv_progress_of(&S, GC_ACHV_JOJOLANDS, &ph, &pn) && pn == 4 && ph == (p9 ? 1u : 0u));   /* Jodio, Howler, Dragona and Paco The JoJoLands one */
        }
    }

    /* counts of different challengers: 5, 10, 20 and all 34 (the last gives a tier-3 shiny egg) */
    fresh();
    for (int j = 0; j < GC_JOJO_COUNT; j++) {
        gc_achv_jojo_won(&S, j, 100 + j, false); /* a new run each time */
        eval(NULL);
        assert(gc_achv_unlocked(&S, 24) == (j + 1 >= 5));
        assert(gc_achv_unlocked(&S, 25) == (j + 1 >= 10));
        assert(gc_achv_unlocked(&S, GC_ACHV_TWENTY_FACES) == (j + 1 >= 20));
        assert(gc_achv_unlocked(&S, 26) == (j + 1 >= GC_JOJO_COUNT));
        assert(!gc_achv_unlocked(&S, 27));
    }
    assert(S.n_eggs == 1 && S.eggs[0].is_shiny && S.eggs[0].variant_tier == 2 && S.eggs[0].species != 0 && S.eggs[0].tier == 2);

    /* the beaten mask is 64 bits (two profile fields): challengers 32 and 33 (Rohan, Giorno) count towards the totals and the progress line
     * like the first 32 */
    fresh();
    for (int j = 0; j < 3; j++) gc_achv_jojo_won(&S, j, 40 + j, false);
    gc_achv_jojo_won(&S, GC_JOJO_ROHAN, 50, false);
    gc_achv_jojo_won(&S, GC_JOJO_GIORNO, 51, false);
    assert(S.achv.jojo_beaten == 7u && S.achv.jojo_beaten_hi == 3u);
    eval(NULL);
    uint32_t have = 0, need = 0;
    assert(gc_achv_unlocked(&S, 24) && !gc_achv_unlocked(&S, 25));   /* five different challengers, not ten */
    assert(gc_achv_progress_of(&S, 25, &have, &need) && have == 5 && need == 10);
    assert(gc_achv_progress_of(&S, 26, &have, &need) && have == 5 && need == GC_JOJO_COUNT);
    assert(gc_achv_unlocked(&S, gc_achv_jojo_id(GC_JOJO_ROHAN)) && gc_achv_unlocked(&S, gc_achv_jojo_id(GC_JOJO_GIORNO)));
    /* a bit for a character the table does not have (a profile from a later build) counts for nothing, and neither do the ones it does have
     * towards another one's achievement */
    fresh();
    S.achv.jojo_beaten_x[0] = 0xFFFFC000u;              /* indexes 78..95 */
    S.achv.jojo_beaten_x[1] = 0xFFFFFFFFu;              /* and 96..127 */
    eval(NULL);
    for (int j = 0; j < GC_JOJO_COUNT; j++) assert(!gc_achv_unlocked(&S, gc_achv_jojo_id(j)));
    assert(!gc_achv_unlocked(&S, 24) && gc_achv_progress_of(&S, 24, &have, &need) && have == 0);
    S.achv.jojo_beaten = 0xFFFFFFFFu;                   /* all 32 of the first two words and fourteen of the third: all 78 */
    S.achv.jojo_beaten_hi = 0xFFFFFFFFu;
    S.achv.jojo_beaten_x[0] |= 0x3FFFu;
    eval(NULL);
    assert(gc_achv_progress_of(&S, 26, &have, &need) && have == GC_JOJO_COUNT && need == GC_JOJO_COUNT && gc_achv_unlocked(&S, 26));
    fresh();
    gc_achv_jojo_won(&S, 100, 1, false);                /* an index the table does not have is refused: nothing recorded */
    gc_achv_jojo_won(&S, GC_JOJO_COUNT, 1, false);
    assert(S.achv.jojo_battles == 0 && S.achv.jojo_beaten == 0 && S.achv.jojo_beaten_hi == 0 && S.achv.jojo_beaten_x[0] == 0 && S.achv.jojo_beaten_x[1] == 0);
    /* the third word: a challenger past 63 is kept there, in his own bit, clean or not */
    gc_achv_jojo_won(&S, GC_JOJO_OLDJOSEPH, 1, true);
    assert(S.achv.jojo_beaten_x[0] == 1u << (GC_JOJO_OLDJOSEPH - 64) && S.achv.jojo_clean_mask_x[0] == 1u << (GC_JOJO_OLDJOSEPH - 64) && S.achv.jojo_beaten_hi == 0);
    eval(NULL);
    assert(gc_achv_unlocked(&S, gc_achv_jojo_id(GC_JOJO_OLDJOSEPH)) && gc_achv_unlocked(&S, gc_achv_flawless_id(GC_JOJO_OLDJOSEPH)));

    /* Twenty Faces: the line, the reward (one Premium voucher) and where it sits in the list */
    {
        fresh();
        for (int j = 0; j < 20; j++) gc_achv_jojo_won(&S, j, 200 + j, false);
        eval(NULL);
        uint32_t h, n;
        assert(gc_achv_progress_of(&S, GC_ACHV_TWENTY_FACES, &h, &n) && h == 20 && n == 20);
        assert(S.voucher_counts[GC_VOUCHER_PREMIUM] == 1);
    }

    /* the list order: a permutation of the ids, by Part with a section each (lorenzo, 2026-11-23). The Part of each challenger is written out here by hand
     * (the canon), not read from the table under test. */
    {
        int seen[GC_ACHV_COUNT] = {0}, pos_of[GC_ACHV_COUNT];
        for (int pos = 0; pos < GC_ACHV_COUNT; pos++) {
            const int id = gc_achv_order(pos);
            assert(id >= 0 && id < GC_ACHV_COUNT && !seen[id]);
            seen[id] = 1;
            pos_of[id] = pos;
        }
        assert(gc_achv_order(-1) == -1 && gc_achv_order(GC_ACHV_COUNT) == -1);
        assert(gc_achv_section(-1) == -1 && gc_achv_section(GC_ACHV_COUNT) == -1);
        assert(gc_achv_section_name(-1) == NULL && gc_achv_section_name(GC_SECTION_COUNT) == NULL);

        /* the sections come in order and none is empty, each with its own title */
        int first_of[GC_SECTION_COUNT], count_of[GC_SECTION_COUNT] = {0};
        for (int sct = 0; sct < GC_SECTION_COUNT; sct++) first_of[sct] = -1;
        for (int pos = 0; pos < GC_ACHV_COUNT; pos++) {
            const int sct = gc_achv_section(pos);
            assert(sct >= 0 && sct < GC_SECTION_COUNT);
            assert(pos == 0 || sct >= gc_achv_section(pos - 1));
            if (first_of[sct] < 0) first_of[sct] = pos;
            count_of[sct]++;
        }
        for (int sct = 0; sct < GC_SECTION_COUNT; sct++) {
            assert(count_of[sct] > 0 && gc_achv_section_name(sct) && gc_achv_section_name(sct)[0]);
            for (int o = 0; o < sct; o++) assert(strcmp(gc_achv_section_name(sct), gc_achv_section_name(o)) != 0);
        }
        assert(!strcmp(gc_achv_section_name(GC_SECTION_PART3), "Part 3: Stardust Crusaders"));
        assert(!strcmp(gc_achv_section_name(GC_SECTION_PART8), "Part 8: JoJolion"));

        /* every challenger is in the Part JoJo's canon puts him in, his "Flawless X" right after his "Defeat X", the table order kept inside a Part */
        static const struct { int jojo, part; } canon[] = {
            {GC_JOJO_JONATHAN, 1}, {GC_JOJO_SPEEDWAGON, 1}, {GC_JOJO_TARKUS, 1}, {GC_JOJO_ZEPPELI, 1},
            {GC_JOJO_KARS, 2}, {GC_JOJO_WAMUU, 2}, {GC_JOJO_ESIDISI, 2}, {GC_JOJO_JOSEPH, 2}, {GC_JOJO_STROHEIM, 2}, {GC_JOJO_CAESAR, 2}, {GC_JOJO_LISALISA, 2}, {GC_JOJO_SANTANA, 2}, {GC_JOJO_STRAIZO, 2},
            {GC_JOJO_JOTARO, 3}, {GC_JOJO_DIO, 3}, {GC_JOJO_POLNAREFF, 3}, {GC_JOJO_KAKYOIN, 3}, {GC_JOJO_AVDOL, 3}, {GC_JOJO_VANILLAICE, 3}, {GC_JOJO_HOLHORSE, 3}, {GC_JOJO_IGGY, 3}, {GC_JOJO_OINGO, 3}, {GC_JOJO_DIO_HEAVEN, 3}, {GC_JOJO_PETSHOP, 3}, {GC_JOJO_MARIAH, 3}, {GC_JOJO_OLDJOSEPH, 3},
            {GC_JOJO_KOICHI, 4}, {GC_JOJO_KIRA, 4}, {GC_JOJO_JOSUKE, 4}, {GC_JOJO_ROHAN, 4}, {GC_JOJO_SHIGECHI, 4}, {GC_JOJO_OKUYASU, 4}, {GC_JOJO_AKIRA, 4},
            {GC_JOJO_DIAVOLO, 5}, {GC_JOJO_MISTA, 5}, {GC_JOJO_RISOTTO, 5}, {GC_JOJO_GIORNO, 5}, {GC_JOJO_BRUNO, 5}, {GC_JOJO_ABBACCHIO, 5}, {GC_JOJO_NARANCIA, 5},
            {GC_JOJO_GHIACCIO, 5}, {GC_JOJO_PROSCIUTTO, 5}, {GC_JOJO_TRISH, 5}, {GC_JOJO_CIOCCOLATA, 5}, {GC_JOJO_MARIOZUCCHERO, 5}, {GC_JOJO_FUGO, 5},
            {GC_JOJO_JOLYNE, 6}, {GC_JOJO_PUCCI, 6}, {GC_JOJO_WEATHER, 6}, {GC_JOJO_HERMES, 6}, {GC_JOJO_FF, 6}, {GC_JOJO_NARCISO, 6}, {GC_JOJO_JOHNGALLI, 6}, {GC_JOJO_KENZOU, 6}, {GC_JOJO_SPORTSMAXX, 6}, {GC_JOJO_WESTWOOD, 6},
            {GC_JOJO_VALENTINE, 7}, {GC_JOJO_GYRO, 7}, {GC_JOJO_JOHNNY, 7}, {GC_JOJO_SANDMAN, 7}, {GC_JOJO_DIEGO, 7}, {GC_JOJO_MOUNTAINTIM, 7}, {GC_JOJO_BLACKMORE, 7}, {GC_JOJO_RINGO, 7}, {GC_JOJO_STEVENLUCY, 7}, {GC_JOJO_POCOLOCO, 7}, {GC_JOJO_HOTPANTS, 7},
            {GC_JOJO_TOORU, 8}, {GC_JOJO_GAPPY, 8}, {GC_JOJO_TAMAKIDAMO, 8}, {GC_JOJO_JOSHU, 8}, {GC_JOJO_NORISUKE, 8}, {GC_JOJO_YASUHO, 8}, {GC_JOJO_KEI, 8},
            {GC_JOJO_JODIO, 9}, {GC_JOJO_HOWLER, 9}, {GC_JOJO_DRAGONA, 9}, {GC_JOJO_PACO, 9},
        };
        assert(sizeof canon / sizeof canon[0] == GC_JOJO_COUNT);   /* all of them, once each: a new challenger fails here until he is given his Part */
        int named[GC_JOJO_COUNT] = {0};
        for (size_t k = 0; k < sizeof canon / sizeof canon[0]; k++) {
            const int j = canon[k].jojo, sct = canon[k].part - 1;
            assert(j >= 0 && j < GC_JOJO_COUNT && !named[j]);
            named[j] = 1;
            const int d = gc_achv_jojo_id(j), f = gc_achv_flawless_id(j);
            assert(gc_achv_section(pos_of[d]) == sct && gc_achv_section(pos_of[f]) == sct);
            assert(pos_of[f] == pos_of[d] + 1);
            assert(gc_achv_character(d) == j && gc_achv_character(f) == j);
        }
        for (int j = 1; j < GC_JOJO_COUNT; j++) {   /* inside a Part, table order */
            for (int o = 0; o < j; o++)
                if (gc_achv_section(pos_of[gc_achv_jojo_id(o)]) == gc_achv_section(pos_of[gc_achv_jojo_id(j)])) assert(pos_of[gc_achv_jojo_id(o)] < pos_of[gc_achv_jojo_id(j)]);
        }
        assert(gc_achv_character(17) == -1 && gc_achv_character(GC_ACHV_DARBY) == -1 && gc_achv_character(GC_ACHV_JOBIN) == -1 && gc_achv_character(GC_ACHV_JOJOLION) == -1 &&
               gc_achv_character(GC_ACHV_PHANTOM_BLOOD) == -1 && gc_achv_character(GC_ACHV_JOJOLANDS) == -1);
        assert(gc_achv_character(-1) == -1 && gc_achv_character(GC_ACHV_COUNT) == -1);

        /* the members of a set that is not a Part's own: the Pillar Men are Kars, Wamuu and Esidisi, written out here; nothing else has any (the Part sets
         * show a logo, the counts and feats are about nobody) */
        assert(gc_achv_members(17) == ((1ull << GC_JOJO_KARS) | (1ull << GC_JOJO_WAMUU) | (1ull << GC_JOJO_ESIDISI)));
        for (int id = -2; id < GC_ACHV_COUNT + 3; id++)
            if (id != 17) assert(gc_achv_members(id) == 0);
        for (int j = 0; j < GC_JOJO_COUNT; j++)   /* and each of them is a challenger of Part 2 */
            if (j < 64 && gc_achv_members(17) >> j & 1) assert(gc_achv_section(pos_of[gc_achv_jojo_id(j)]) == GC_SECTION_PART2);

        /* the sets close their Part: the Pillar Men and Battle Tendency in Part 2, one each in 3..7, JoJolion in 8, Phantom Blood in 1; D'Arby's two before Stardust Crusaders in
         * Part 3 and Jobin's two before JoJolion in Part 8, each pair after the Part's challengers */
        static const struct { int id, part; } closers[] = {{18, 2}, {19, 3}, {20, 4}, {21, 5}, {22, 6}, {23, 7}, {GC_ACHV_JOJOLION, 8}, {GC_ACHV_PHANTOM_BLOOD, 1}, {GC_ACHV_JOJOLANDS, 9}};
        for (size_t k = 0; k < sizeof closers / sizeof closers[0]; k++) {
            const int sct = closers[k].part - 1;
            assert(gc_achv_section(pos_of[closers[k].id]) == sct);
            assert(first_of[sct] + count_of[sct] - 1 == pos_of[closers[k].id]);   /* the last of its Part */
        }
        assert(pos_of[17] + 1 == pos_of[18]);   /* the Pillar Men right before Battle Tendency */
        assert(gc_achv_section(pos_of[GC_ACHV_DARBY]) == GC_SECTION_PART3 && pos_of[GC_ACHV_DARBY_REMATCH] == pos_of[GC_ACHV_DARBY] + 1);
        assert(pos_of[GC_ACHV_DARBY_REMATCH] + 1 == pos_of[19] && pos_of[GC_ACHV_DARBY] > pos_of[gc_achv_flawless_id(GC_JOJO_IGGY)]);
        assert(gc_achv_section(pos_of[GC_ACHV_JOBIN]) == GC_SECTION_PART8 && pos_of[GC_ACHV_JOBIN_PUNISH] == pos_of[GC_ACHV_JOBIN] + 1);
        assert(pos_of[GC_ACHV_JOBIN_PUNISH] + 1 == pos_of[GC_ACHV_JOJOLION] && pos_of[GC_ACHV_JOBIN] > pos_of[gc_achv_flawless_id(GC_JOJO_TOORU)]);
        /* Part 1 has four challengers and the Phantom Blood set, Part 9 four challengers (Jodio, Howler, Dragona, Paco) and The JoJoLands */
        assert(count_of[GC_SECTION_PART1] == 9 && count_of[GC_SECTION_PART9] == 9);

        /* the counts and feats of every Part: Five, Ten, Twenty, Every Face, Hat Trick, Hundred Duels, Untouched */
        assert(count_of[GC_SECTION_ALL] == 7);
        static const int all_ids[7] = {24, 25, GC_ACHV_TWENTY_FACES, 26, 27, 28, 29};
        for (int k = 0; k < 7; k++) assert(gc_achv_order(first_of[GC_SECTION_ALL] + k) == all_ids[k]);

        /* the other groups, each in id order and nothing of D'Arby's or Jobin's left in the runs */
        static const struct { int sct, first, last; } rest[] = {{GC_SECTION_RUNS, 30, 43}, {GC_SECTION_COLLECTION, 44, 59}, {GC_SECTION_EGGS, 60, 67},
                                                                {GC_SECTION_TRAINERS, 68, 90}, {GC_SECTION_FOOTBALL, 91, 99}};
        for (size_t k = 0; k < sizeof rest / sizeof rest[0]; k++) {
            assert(count_of[rest[k].sct] == rest[k].last - rest[k].first + 1);
            for (int id = rest[k].first; id <= rest[k].last; id++) assert(gc_achv_order(first_of[rest[k].sct] + id - rest[k].first) == id);
        }
        assert(gc_achv_section(pos_of[GC_ACHV_JOBIN]) != GC_SECTION_RUNS && gc_achv_section(pos_of[GC_ACHV_DARBY]) != GC_SECTION_RUNS);
    }

    /* three in one run; the count belongs to a run */
    fresh();
    gc_achv_jojo_won(&S, 0, 5, false);
    gc_achv_jojo_won(&S, 1, 5, false);
    eval(NULL);
    assert(!gc_achv_unlocked(&S, 27));
    gc_achv_jojo_won(&S, 2, 6, false);   /* another run: counts from one */
    eval(NULL);
    assert(!gc_achv_unlocked(&S, 27));
    gc_achv_jojo_won(&S, 3, 6, false);
    gc_achv_jojo_won(&S, 4, 6, false);
    eval(NULL);
    assert(gc_achv_unlocked(&S, 27) && S.achv.best_run_jojo == 3);

    /* a clean win; a win with a faint is not one */
    fresh();
    gc_achv_jojo_won(&S, 0, 1, false);
    eval(NULL);
    assert(!gc_achv_unlocked(&S, 29));
    gc_achv_jojo_won(&S, 0, 1, true);
    eval(NULL);
    assert(gc_achv_unlocked(&S, 29) && S.voucher_counts[GC_VOUCHER_PLUS] == 1);

    /* a hundred battles: a legendary egg, and the gift moves neither the pity counters nor the pull statistics */
    fresh();
    S.egg_pity[3] = 5;
    for (int i = 0; i < 99; i++) gc_achv_jojo_won(&S, i % 3, 9, false);
    eval(NULL);
    assert(!gc_achv_unlocked(&S, 28) && S.n_eggs == 0);
    gc_achv_jojo_won(&S, 0, 9, false);
    assert(!gc_achv_unlocked(&S, 28));
    {
        gc_achv_new n;
        eval(&n);
        assert(gc_achv_unlocked(&S, 28));
        assert(S.n_eggs == 1 && S.eggs[0].tier == 3 && S.eggs[0].species != 0);
        assert(S.egg_pity[3] == 5 && S.stats.eggs_pulled == 0 && S.stats.legendary_eggs_pulled == 0);
    }
    {
        gc_system copy;
        fresh();
        for (int i = 0; i < 100; i++) gc_achv_jojo_won(&S, 0, 9, false);
        memcpy(&copy, &S, sizeof copy);
        gc_achv_evaluate(&S, "same", 5, NULL);
        gc_achv_evaluate(&copy, "same", 5, NULL);
        assert(S.n_eggs == 1 && S.eggs[0].id == copy.eggs[0].id && S.eggs[0].species == copy.eggs[0].species); /* the same text gives the same egg */
    }

    /* a full egg list holds the egg reward back, without losing the progress, until there is room */
    fresh();
    for (int i = 0; i < 99; i++) assert(gc_system_add_egg(&S, 1000 + i, 10, 0, 1));
    for (int i = 0; i < 100; i++) gc_achv_jojo_won(&S, 0, 9, false);
    eval(NULL);
    assert(!gc_achv_unlocked(&S, 28) && S.n_eggs == 99);
    assert(gc_achv_unlocked(&S, 0));
    S.n_eggs--;
    eval(NULL);
    assert(gc_achv_unlocked(&S, 28) && S.n_eggs == 99);

    /* save and load keep the progress and the unlocks; a profile with no progress is saved as before (no extra section) */
    {
        static uint8_t buf[4 << 20];
        fresh();
        size_t plain = gc_system_save(&S, buf, sizeof buf);
        assert(plain > 0);
        assert(!has_text(buf, plain, "achv"));
        gc_achv_jojo_won(&S, GC_JOJO_DIO, 77, true);
        gc_achv_jojo_won(&S, GC_JOJO_KARS, 77, false);
        eval(NULL);
        size_t n = gc_system_save(&S, buf, sizeof buf);
        assert(n > plain);
        static gc_system loaded;
        const char *why = NULL;
        gc_system_init_defaults(&loaded);
        assert(gc_system_load(&loaded, buf, n, &why));
        assert(!memcmp(&loaded.achv, &S.achv, sizeof S.achv));
        assert(gc_achv_unlocked(&loaded, GC_JOJO_DIO) && gc_achv_unlocked(&loaded, GC_JOJO_KARS));
        assert(loaded.voucher_counts[0] == S.voucher_counts[0]);
    }

    /* the upper half of achievement_flags (slots 256..511): saved in a section of its own only once one is set, and loaded back; a profile without it
     * (every profile before it) loads with none, and upstream's own flags (192..) and ours are kept apart */
    {
        static uint8_t buf[4 << 20];
        static gc_system loaded;
        const char *why = NULL;
        fresh();
        S.achievement_flags[GC_ACHV_CLASSIC_VICTORY] = 1;
        S.achievement_flags[191] = 1;
        S.achievement_flags[255] = 1;
        size_t low = gc_system_save(&S, buf, sizeof buf);
        S.achievement_flags[255] = 0;
        assert(low > 0 && gc_system_save(&S, buf, sizeof buf) == low);   /* the section names are hashed: its absence shows in the size */
        gc_system_init_defaults(&loaded);
        memset(loaded.achievement_flags + 256, 1, 256);   /* whatever was there before the load is replaced */
        assert(gc_system_load(&loaded, buf, low, &why));
        for (int s = 256; s < 512; s++) assert(loaded.achievement_flags[s] == 0);
        assert(loaded.achievement_flags[GC_ACHV_CLASSIC_VICTORY] && loaded.achievement_flags[191]);
        S.achievement_flags[256] = 1;
        S.achievement_flags[gc_achv_slot(GC_ACHV_MAX - 1)] = 1;
        S.achievement_flags[300] = 1;
        size_t high = gc_system_save(&S, buf, sizeof buf);
        assert(high >= low + 256);
        gc_system_init_defaults(&loaded);
        assert(gc_system_load(&loaded, buf, high, &why));
        assert(!memcmp(loaded.achievement_flags, S.achievement_flags, sizeof S.achievement_flags));
        assert(loaded.achievement_flags[511] && loaded.achievement_flags[256] && loaded.achievement_flags[300] && !loaded.achievement_flags[299]);
        /* an achievement of ours past 191 would read its own slot, never upstream's: with upstream's 192 set, a high id reads unlocked only from its slot */
        fresh();
        memset(S.achievement_flags + GC_ACHV_UPSTREAM_FIRST, 1, GC_ACHV_UPSTREAM_SLOTS);
        for (int id = 0; id < GC_ACHV_COUNT; id++) assert(!gc_achv_unlocked(&S, id));
    }

    /* group B, the runs: Classic win counts (game-core counts them in stats.classic_wins), each with its reward */
    {
        static const struct { int id; uint32_t wins; } WINS[] = {{30, 1}, {31, 5}, {32, 10}, {33, 25}, {34, 50}};
        for (unsigned k = 0; k < sizeof WINS / sizeof WINS[0]; k++) {
            fresh();
            S.stats.classic_wins = WINS[k].wins - 1;
            eval(NULL);
            assert(!gc_achv_unlocked(&S, WINS[k].id));              /* one short */
            S.stats.classic_wins = WINS[k].wins;
            eval(NULL);
            assert(gc_achv_unlocked(&S, WINS[k].id));
            for (unsigned j = k + 1; j < sizeof WINS / sizeof WINS[0]; j++) assert(!gc_achv_unlocked(&S, WINS[j].id));   /* the next ones wait */
        }
        fresh();
        S.stats.classic_wins = 50;
        gc_achv_new fresh_n;
        eval(&fresh_n);
        assert(fresh_n.n == 5);
        assert(S.n_eggs == 2);                                       /* the Legendary egg and the tier 3 shiny egg */
        assert(S.eggs[0].tier == 3 || S.eggs[1].tier == 3);
        assert(S.eggs[0].variant_tier == 2 || S.eggs[1].variant_tier == 2);
        fresh();
        gc_achv_run_won(&S, false, 0);
        eval(NULL);
        assert(!gc_achv_unlocked(&S, 35));                           /* a Classic win is no Custom win */
        gc_achv_run_won(&S, true, 0);
        eval(NULL);
        assert(gc_achv_unlocked(&S, 35) && !gc_achv_unlocked(&S, 36));
        for (int i = 0; i < 9; i++) gc_achv_run_won(&S, true, 0);
        eval(NULL);
        assert(gc_achv_unlocked(&S, 36));
    }
    /* D'Arby the Gambler: one achievement, for beating him at either wager (lorenzo 2026-11-18); nothing else gives it */
    {
        fresh();
        eval(NULL);
        assert(!gc_achv_unlocked(&S, GC_ACHV_DARBY) && !gc_achv_unlocked(&S, GC_ACHV_DARBY));
        gc_achv_run_won(&S, true, 0);
        eval(NULL);
        assert(!gc_achv_unlocked(&S, GC_ACHV_DARBY));
        const uint32_t before = vouchers();
        gc_achv_darby_won(&S);
        gc_achv_new nw;
        eval(&nw);
        assert(gc_achv_unlocked(&S, GC_ACHV_DARBY) && S.achv.darby_wins == 1 && vouchers() == before + 2);   /* two Regular vouchers, once */
        gc_achv_darby_won(&S);
        gc_achv_darby_won(NULL);
        eval(NULL);
        assert(vouchers() == before + 2 && S.achv.darby_wins == 2);
        /* his rematch won (lorenzo 2026-11-18): "Debt Paid in Full", the Flawless JoJo reward (two Regular vouchers), once; the hand's wins never give it */
        assert(!gc_achv_unlocked(&S, GC_ACHV_DARBY_REMATCH) && !strcmp(gc_achv_defs[GC_ACHV_DARBY_REMATCH].name, "Debt Paid in Full"));
        assert(gc_achv_defs[GC_ACHV_DARBY_REMATCH].reward == gc_achv_defs[GC_ACHV_FLAWLESS_FIRST].reward && gc_achv_defs[GC_ACHV_DARBY_REMATCH].arg == gc_achv_defs[GC_ACHV_FLAWLESS_FIRST].arg
               && gc_achv_defs[GC_ACHV_DARBY_REMATCH].n == gc_achv_defs[GC_ACHV_FLAWLESS_FIRST].n);
        const uint32_t before2 = vouchers();
        gc_achv_darby_rematch_won(&S);
        gc_achv_darby_rematch_won(NULL);
        eval(NULL);
        assert(gc_achv_unlocked(&S, GC_ACHV_DARBY_REMATCH) && S.achv.darby_rematch_wins == 1 && vouchers() == before2 + 2);
        gc_achv_darby_rematch_won(&S);
        eval(NULL);
        assert(vouchers() == before2 + 2);
    }
    /* Jobin's two (lorenzo 2026-11-23): his titles; the beetle duel won gives the normal JoJo reward (one Regular voucher), the team beaten after being caught the
     * Flawless one (two); each once, and the counters are separate */
    {
        fresh();
        assert(!strcmp(gc_achv_defs[GC_ACHV_JOBIN].name, "Not quite a lamborghini gallardo, but it will do") && !strcmp(gc_achv_defs[GC_ACHV_JOBIN_PUNISH].name, "cheated and got away with it"));
        assert(gc_achv_defs[GC_ACHV_JOBIN].reward == gc_achv_defs[gc_achv_jojo_id(0)].reward && gc_achv_defs[GC_ACHV_JOBIN].arg == gc_achv_defs[gc_achv_jojo_id(0)].arg
               && gc_achv_defs[GC_ACHV_JOBIN].n == gc_achv_defs[gc_achv_jojo_id(0)].n);
        assert(gc_achv_defs[GC_ACHV_JOBIN_PUNISH].reward == gc_achv_defs[GC_ACHV_FLAWLESS_FIRST].reward && gc_achv_defs[GC_ACHV_JOBIN_PUNISH].arg == gc_achv_defs[GC_ACHV_FLAWLESS_FIRST].arg
               && gc_achv_defs[GC_ACHV_JOBIN_PUNISH].n == gc_achv_defs[GC_ACHV_FLAWLESS_FIRST].n);
        const uint32_t before = vouchers();
        assert(!gc_achv_unlocked(&S, GC_ACHV_JOBIN) && !gc_achv_unlocked(&S, GC_ACHV_JOBIN_PUNISH));
        gc_achv_jobin_won(&S);
        gc_achv_jobin_won(NULL);
        eval(NULL);
        assert(gc_achv_unlocked(&S, GC_ACHV_JOBIN) && !gc_achv_unlocked(&S, GC_ACHV_JOBIN_PUNISH) && S.achv.jobin_wins == 1 && vouchers() == before + gc_achv_defs[GC_ACHV_JOBIN].n);
        gc_achv_jobin_won(&S);
        eval(NULL);
        assert(vouchers() == before + gc_achv_defs[GC_ACHV_JOBIN].n);
        const uint32_t before2 = vouchers();
        gc_achv_jobin_punish_won(&S);
        gc_achv_jobin_punish_won(NULL);
        eval(NULL);
        assert(gc_achv_unlocked(&S, GC_ACHV_JOBIN_PUNISH) && S.achv.jobin_punish_wins == 1 && vouchers() == before2 + gc_achv_defs[GC_ACHV_JOBIN_PUNISH].n);
        gc_achv_jobin_punish_won(&S);
        eval(NULL);
        assert(vouchers() == before2 + gc_achv_defs[GC_ACHV_JOBIN_PUNISH].n);
    }
    /* waves: only the best is kept, and a lower wave never lowers it */
    {
        static const struct { int id; uint32_t wave; } W[] = {{37, 50}, {38, 100}, {39, 150}, {40, 190}};
        fresh();
        for (unsigned k = 0; k < 4; k++) {
            gc_achv_wave_reached(&S, W[k].wave - 1);
            eval(NULL);
            assert(!gc_achv_unlocked(&S, W[k].id));
            gc_achv_wave_reached(&S, W[k].wave);
            eval(NULL);
            assert(gc_achv_unlocked(&S, W[k].id));
        }
        gc_achv_wave_reached(&S, 3);
        assert(S.achv.best_wave == 190);
        uint32_t h, n;
        assert(gc_achv_progress_of(&S, 40, &h, &n) && h == 190 && n == 190);
        fresh();
        gc_achv_wave_reached(&S, 120);
        assert(gc_achv_progress_of(&S, 39, &h, &n) && h == 120 && n == 150);
    }
    /* feats: each of its own, and a win without any feat gives none */
    {
        static const struct { int id; uint8_t feat; } F[] = {{41, GC_FEAT_SIX_UNEVOLVED}, {42, GC_FEAT_SOLO}, {43, GC_FEAT_NO_BALL}};
        for (unsigned k = 0; k < 3; k++) {
            fresh();
            gc_achv_run_won(&S, false, 0);
            eval(NULL);
            for (unsigned j = 0; j < 3; j++) assert(!gc_achv_unlocked(&S, F[j].id));
            gc_achv_run_won(&S, false, F[k].feat);
            eval(NULL);
            for (unsigned j = 0; j < 3; j++) assert(gc_achv_unlocked(&S, F[j].id) == (j == k));
        }
    }
    /* group B survives a save */
    {
        fresh();
        gc_achv_wave_reached(&S, 77);
        gc_achv_run_won(&S, true, GC_FEAT_SOLO | GC_FEAT_NO_BALL);
        static uint8_t buf[600000];
        size_t n = gc_system_save(&S, buf, sizeof buf);
        static gc_system loaded;
        const char *why = NULL;
        gc_system_init_defaults(&loaded);
        assert(n && gc_system_load(&loaded, buf, n, &why));
        assert(!memcmp(&loaded.achv, &S.achv, sizeof S.achv) && loaded.achv.best_wave == 77 && loaded.achv.custom_wins == 1);
    }

    /* group F, the football counters survive a save, and an old save (no counters) loads them at zero */
    {
        fresh();
        gc_achv_football_won(&S, 12, 2, 3, 4);
        static uint8_t buf[600000];
        size_t n = gc_system_save(&S, buf, sizeof buf);
        static gc_system loaded;
        const char *why = NULL;
        gc_system_init_defaults(&loaded);
        assert(n && gc_system_load(&loaded, buf, n, &why));
        assert(!memcmp(&loaded.achv, &S.achv, sizeof S.achv));
        assert(loaded.achv.fb_wins == 12 && loaded.achv.fb_titles == 2 && loaded.achv.fb_shutouts == 3 && loaded.achv.fb_blowouts == 4);
        eval(NULL);
        assert(gc_achv_unlocked(&S, 92) && gc_achv_unlocked(&S, 98) && gc_achv_unlocked(&S, 99) && !gc_achv_unlocked(&S, 93) && !gc_achv_unlocked(&S, 96));
    }

    /* group C, the collection: the Pokedex of the profile */
    {
        static int all[1100], n_all, leg[200], n_leg, myth[100], n_myth;
        for (int i = 0; i < pr_species_gen_count; i++) {
            const pr_species_gen *g = &pr_species_gens[i];
            if (g->id < 1 || g->id > 1025 || !g->catchable) continue;
            all[n_all++] = g->id;
            if (g->legendary || g->sub_legendary) leg[n_leg++] = g->id;
            if (g->mythical) myth[n_myth++] = g->id;
        }
        assert(n_all > 900 && n_leg > 10 && n_myth > 5);
        static const struct { int id; int n; } CAUGHT[] = {{44, 10}, {45, 50}, {46, 100}, {47, 250}, {48, 500}};
        for (unsigned k = 0; k < 5; k++) {
            fresh();
            /* the species that are not legendary, so the count is only the count */
            static gc_system base;
            gc_system_init_defaults(&base);
            int put = 0, i = 0;
            for (; i < n_all && put < CAUGHT[k].n - 1; i++)
                if (!base.dex[all[i]].caught_attr) { S.dex[all[i]].caught_attr = 1; put++; }
            eval(NULL);
            assert(!gc_achv_unlocked(&S, CAUGHT[k].id));
            while (base.dex[all[i]].caught_attr) i++;
            S.dex[all[i]].caught_attr = 1;
            eval(NULL);
            assert(gc_achv_unlocked(&S, CAUGHT[k].id));
            if (k < 4) assert(!gc_achv_unlocked(&S, CAUGHT[k + 1].id));
        }
        assert(S.voucher_counts[GC_VOUCHER_GOLDEN] >= 1);
        fresh();
        for (int i = 0; i < n_all - 1; i++) S.dex[all[i]].caught_attr = 1;
        eval(NULL);
        assert(!gc_achv_unlocked(&S, 49) && !gc_achv_unlocked(&S, 59));
        S.dex[all[n_all - 1]].caught_attr = 1;
        eval(NULL);
        assert(gc_achv_unlocked(&S, 49) && gc_achv_unlocked(&S, 58) && gc_achv_unlocked(&S, 59) && gc_achv_unlocked(&S, 56));
        /* a species that cannot be caught is not needed, and caught ones do not count for "every species" */
        fresh();
        int uncatchable = 0;
        for (int i = 0; i < pr_species_gen_count; i++)
            if (pr_species_gens[i].id >= 1 && pr_species_gens[i].id <= 1025 && !pr_species_gens[i].catchable) { uncatchable = pr_species_gens[i].id; break; }
        if (uncatchable) {
            for (int i = 0; i < n_all; i++) S.dex[all[i]].caught_attr = 1;
            eval(NULL);
            assert(gc_achv_unlocked(&S, 49));                  /* without the uncatchable one */
        }
        /* a legendary that cannot be caught is no part of "every legendary", and one caught does not stand in for a missing one */
        {
            int odd = 0;
            for (int i = 0; i < pr_species_gen_count && !odd; i++) {
                const pr_species_gen *g = &pr_species_gens[i];
                if (g->id >= 1 && g->id <= 1025 && !g->catchable && (g->legendary || g->sub_legendary)) odd = g->id;
            }
            fresh();
            for (int i = 0; i < n_leg - 1; i++) S.dex[leg[i]].caught_attr = 1;
            if (odd) S.dex[odd].caught_attr = 1;
            eval(NULL);
            assert(!gc_achv_unlocked(&S, 56));
        }
        /* shinies */
        fresh();
        S.dex[all[0]].caught_attr = 1 | 2;
        eval(NULL);
        assert(gc_achv_unlocked(&S, 50) && !gc_achv_unlocked(&S, 51) && !gc_achv_unlocked(&S, 53));
        for (int i = 1; i < 4; i++) S.dex[all[i]].caught_attr = 1 | 2;
        eval(NULL);
        assert(!gc_achv_unlocked(&S, 51));                            /* four shinies are not five */
        S.dex[all[4]].caught_attr = 1 | 2;
        eval(NULL);
        assert(gc_achv_unlocked(&S, 51) && !gc_achv_unlocked(&S, 52));
        for (int i = 5; i < 25; i++) S.dex[all[i]].caught_attr = 1 | 2;
        eval(NULL);
        assert(gc_achv_unlocked(&S, 52));
        assert(S.n_eggs == 1 && S.eggs[0].variant_tier == 2);   /* the guaranteed tier 3 shiny egg */
        fresh();
        S.dex[all[0]].caught_attr = 1 | 64;                        /* tier 3 variant but not shiny */
        eval(NULL);
        assert(!gc_achv_unlocked(&S, 53) && !gc_achv_unlocked(&S, 50));
        S.dex[all[0]].caught_attr = 1 | 2 | 64;
        eval(NULL);
        assert(gc_achv_unlocked(&S, 53));
        /* legendaries and mythicals */
        fresh();
        S.dex[leg[0]].caught_attr = 1;
        eval(NULL);
        assert(gc_achv_unlocked(&S, 54) && !gc_achv_unlocked(&S, 55) && !gc_achv_unlocked(&S, 57));
        for (int i = 1; i < 5; i++) S.dex[leg[i]].caught_attr = 1;
        eval(NULL);
        assert(gc_achv_unlocked(&S, 55) && !gc_achv_unlocked(&S, 56));
        for (int i = 0; i < n_leg - 1; i++) S.dex[leg[i]].caught_attr = 1;
        eval(NULL);
        assert(!gc_achv_unlocked(&S, 56));
        S.dex[leg[n_leg - 1]].caught_attr = 1;
        eval(NULL);
        assert(gc_achv_unlocked(&S, 56) && S.n_eggs >= 1);
        fresh();
        S.dex[myth[0]].caught_attr = 1;
        eval(NULL);
        assert(gc_achv_unlocked(&S, 57));
        /* one generation: Generation 1 (1..151) caught, nothing else */
        fresh();
        for (int i = 0; i < n_all && all[i] <= 151; i++) S.dex[all[i]].caught_attr = 1;
        eval(NULL);
        assert(gc_achv_unlocked(&S, 58) && !gc_achv_unlocked(&S, 59));
        uint32_t h, n;
        assert(gc_achv_progress_of(&S, 59, &h, &n) && h == 1 && n == 9);
        fresh();
        for (int i = 0; i < n_all && all[i] <= 151; i++) if (all[i] != 25) S.dex[all[i]].caught_attr = 1;
        eval(NULL);
        assert(!gc_achv_unlocked(&S, 58));                          /* Pikachu missing */
        fresh();
        S.dex[252].caught_attr = 0;                                 /* the first of the next generation is a starter a new profile has */
        for (int i = 0; i < n_all; i++) if (all[i] > 151 && all[i] <= 251) S.dex[all[i]].caught_attr = 1;
        eval(NULL);
        assert(gc_achv_unlocked(&S, 58));                           /* any one generation, not the first */
        /* nothing caught: nothing unlocked, and it does not change the profile */
        fresh();
        assert(eval(NULL) == 0);                                    /* the starting species are not catches */
    }

    /* group D, the eggs */
    {
        static const struct { int id; uint32_t n; } H[] = {{60, 1}, {61, 10}, {62, 50}, {63, 100}, {64, 500}};
        for (unsigned k = 0; k < 5; k++) {
            fresh();
            S.stats.total_hatches = H[k].n - 1;
            eval(NULL);
            assert(!gc_achv_unlocked(&S, H[k].id));
            S.stats.total_hatches = H[k].n;
            eval(NULL);
            assert(gc_achv_unlocked(&S, H[k].id));
            if (k < 4) assert(!gc_achv_unlocked(&S, H[k + 1].id));
        }
        static const struct { int id; int tier; bool shiny; } F[] = {{65, 2, false}, {66, 3, false}, {67, 0, true}};
        for (unsigned k = 0; k < 3; k++) {
            fresh();
            gc_achv_egg_hatched(&S, 1, false);                       /* a Rare plain egg is none of them */
            eval(NULL);
            for (unsigned j = 0; j < 3; j++) assert(!gc_achv_unlocked(&S, F[j].id));
            gc_achv_egg_hatched(&S, F[k].tier, F[k].shiny);
            eval(NULL);
            for (unsigned j = 0; j < 3; j++) assert(gc_achv_unlocked(&S, F[j].id) == (j == k));
        }
        fresh();
        gc_achv_egg_hatched(&S, 3, true);
        static uint8_t buf[600000];
        size_t n = gc_system_save(&S, buf, sizeof buf);
        static gc_system loaded;
        const char *why = NULL;
        gc_system_init_defaults(&loaded);
        assert(n && gc_system_load(&loaded, buf, n, &why) && loaded.achv.hatch_feats == (GC_HATCH_LEGENDARY | GC_HATCH_SHINY));
    }

    /* group E, the trainers: the profile's voucherUnlocks, which the first win against a Gym Leader, an Elite Four member or a Champion sets */
    {
        enum { GYMS = 74, ELITES = 42, CHAMPS = 16 };
        uint32_t h, n;
        /* every one of them has a voucher in the reward table, so the real victory sets the bit this group reads (trainer_victory_diff_test and
         * gym_e4_test check the flow itself) */
        for (int t = TRAINER_TYPE_BROCK; t <= TRAINER_TYPE_GRUSHA; t++) {
            pr_reward_trainer_victory tv;
            assert(pr_reward_trainer_victory_rewards(t, false, false, &tv) == 0 && tv.voucher_type >= 0 && tv.unlock_voucher);
        }
        for (int t = TRAINER_TYPE_LORELEI; t <= TRAINER_TYPE_DRAYTON; t++) {
            pr_reward_trainer_victory tv;
            assert(pr_reward_trainer_victory_rewards(t, false, false, &tv) == 0 && tv.voucher_type >= 0 && tv.unlock_voucher);
        }
        for (int t = TRAINER_TYPE_BLUE; t <= TRAINER_TYPE_KIERAN; t++) {
            pr_reward_trainer_victory tv;
            assert(pr_reward_trainer_victory_rewards(t, false, false, &tv) == 0 && tv.voucher_type >= 0 && tv.unlock_voucher);
        }
        assert(TRAINER_TYPE_GRUSHA - TRAINER_TYPE_BROCK + 1 == GYMS && TRAINER_TYPE_DRAYTON - TRAINER_TYPE_LORELEI + 1 == ELITES
               && TRAINER_TYPE_KIERAN - TRAINER_TYPE_BLUE + 1 == CHAMPS);

        /* a new profile has beaten nobody */
        fresh();
        assert(eval(NULL) == 0);
        for (int id = 68; id < GC_ACHV_JOJO2_FIRST; id++) assert(gc_achv_progress_of(&S, id, &h, &n) && h == 0 && n > 0);   /* trainers and football: every one has a count (the ids from 100 are "Defeat X") */

        /* each one alone gives its own first achievement, once, and no count above one */
        for (int t = TRAINER_TYPE_BROCK; t <= TRAINER_TYPE_GRUSHA; t++) {
            fresh();
            S.voucher_unlocks[t] = 1;
            gc_achv_new nn;
            assert(eval(&nn) == 1 && nn.n == 1 && nn.id[0] == 68 && S.voucher_counts[GC_VOUCHER_REGULAR] == 1);
            assert(eval(NULL) == 0);
        }
        for (int t = TRAINER_TYPE_LORELEI; t <= TRAINER_TYPE_DRAYTON; t++) {
            fresh();
            S.voucher_unlocks[t] = 1;
            gc_achv_new nn;
            assert(eval(&nn) == 1 && nn.id[0] == 73 && S.voucher_counts[GC_VOUCHER_REGULAR] == 2);
        }
        for (int t = TRAINER_TYPE_BLUE; t <= TRAINER_TYPE_KIERAN; t++) {
            fresh();
            S.voucher_unlocks[t] = 1;
            gc_achv_new nn;
            assert(eval(&nn) == 1 && nn.id[0] == 77 && S.voucher_counts[GC_VOUCHER_PLUS] == 1);
        }
        /* an evil team boss or a rival is none of them */
        fresh();
        S.voucher_unlocks[TRAINER_TYPE_MAXIE] = 1;
        S.voucher_unlocks[TRAINER_TYPE_RIVAL] = 1;
        S.voucher_unlocks[TRAINER_TYPE_ROCKET_BOSS_GIOVANNI_1] = 1;
        assert(eval(NULL) == 0);

        /* the counts; "every" is the whole table */
        static const struct { int first, last, total; int ids[5]; int need[5]; } SETS[3] = {
            {TRAINER_TYPE_BROCK, TRAINER_TYPE_GRUSHA, GYMS, {68, 69, 70, 71, 72}, {1, 8, 25, 50, GYMS}},
            {TRAINER_TYPE_LORELEI, TRAINER_TYPE_DRAYTON, ELITES, {73, 74, 75, 76, -1}, {1, 4, 16, ELITES, 0}},
            {TRAINER_TYPE_BLUE, TRAINER_TYPE_KIERAN, CHAMPS, {77, 78, 79, -1, -1}, {1, 5, CHAMPS, 0, 0}},
        };
        for (int k = 0; k < 3; k++) {
            fresh();
            int given = 0;
            for (int t = SETS[k].first; t <= SETS[k].last; t++) {
                S.voucher_unlocks[t] = 1;
                given++;
                eval(NULL);
                for (int j = 0; j < 5 && SETS[k].ids[j] >= 0; j++)
                    assert(gc_achv_unlocked(&S, SETS[k].ids[j]) == (given >= SETS[k].need[j]));
            }
            assert(given == SETS[k].total);
            for (int j = 0; j < 5 && SETS[k].ids[j] >= 0; j++) {
                assert(gc_achv_progress_of(&S, SETS[k].ids[j], &h, &n) && h == n && n == (uint32_t)SETS[k].need[j]);
            }
        }
        fresh();
        for (int t = TRAINER_TYPE_BROCK; t < TRAINER_TYPE_GRUSHA; t++) S.voucher_unlocks[t] = 1;   /* all but the last */
        eval(NULL);
        assert(gc_achv_unlocked(&S, 71) && !gc_achv_unlocked(&S, 72));
        assert(gc_achv_progress_of(&S, 72, &h, &n) && h == GYMS - 1 && n == GYMS);

        /* the regions: every member of one unlocks it and only it; one short does not */
        static const int WANT[GC_REGION_COUNT] = {13, 13, 14, 13, 18, 13, 6, 19, 13, 5};   /* gym leaders + Elite Four + one Champion slot */
        for (int r = 0; r < GC_REGION_COUNT; r++) {
            const gc_region *reg = gc_achv_region(r);
            assert(reg && reg->name[0]);
            int members[40], nm = 0;
            if (reg->gym_first)
                for (int t = reg->gym_first; t <= reg->gym_last; t++) members[nm++] = t;
            for (int i = 0; reg->elite[i]; i++) members[nm++] = reg->elite[i];
            members[nm++] = reg->champion[0];
            assert(nm == WANT[r]);
            assert(strstr(gc_achv_defs[GC_ACHV_REGION_FIRST + r].name, reg->name));   /* the achievement is this region's */
            assert(strstr(gc_achv_defs[GC_ACHV_REGION_FIRST + r].desc, reg->name));
            for (int skip = -1; skip < nm; skip++) {
                fresh();
                for (int i = 0; i < nm; i++) if (i != skip) S.voucher_unlocks[members[i]] = 1;
                eval(NULL);
                for (int q = 0; q < GC_REGION_COUNT; q++) {
                    const bool want = q == r && skip < 0;
                    /* Bruno stands in two Elite Fours, but a region also needs its Gym Leaders (and none shares them), so no other region follows */
                    assert(gc_achv_unlocked(&S, GC_ACHV_REGION_FIRST + q) == want);
                }
                assert(gc_achv_progress_of(&S, GC_ACHV_REGION_FIRST + r, &h, &n) && n == (uint32_t)nm && h == (uint32_t)(skip < 0 ? nm : nm - 1));
                assert(!gc_achv_unlocked(&S, GC_ACHV_GRAND_TOUR));
            }
        }
        /* a region's Champion is either of its pair: each one alone completes it, and with neither it is one short */
        for (int r = 0; r < GC_REGION_COUNT; r++) {
            const gc_region *reg = gc_achv_region(r);
            for (int c = -1; reg->champion[c < 0 ? 0 : c]; c++) {
                fresh();
                if (reg->gym_first) for (int t = reg->gym_first; t <= reg->gym_last; t++) S.voucher_unlocks[t] = 1;
                for (int i = 0; reg->elite[i]; i++) S.voucher_unlocks[reg->elite[i]] = 1;
                if (c >= 0) S.voucher_unlocks[reg->champion[c]] = 1;
                eval(NULL);
                assert(gc_achv_unlocked(&S, GC_ACHV_REGION_FIRST + r) == (c >= 0));
            }
        }
        /* Alola and Blueberry have no Gym Leaders: their Elite Four and Champions alone are the whole region */
        assert(gc_achv_region(GC_REGION_ALOLA)->gym_first == 0 && gc_achv_region(GC_REGION_BLUEBERRY)->gym_first == 0);
        assert(!gc_achv_region(-1) && !gc_achv_region(GC_REGION_COUNT));

        /* every region, then the Grand Tour (a tier of the egg reward); one region short is not */
        fresh();
        for (int t = TRAINER_TYPE_BROCK; t <= TRAINER_TYPE_GRUSHA; t++) S.voucher_unlocks[t] = 1;
        for (int t = TRAINER_TYPE_LORELEI; t <= TRAINER_TYPE_DRAYTON; t++) S.voucher_unlocks[t] = 1;
        for (int t = TRAINER_TYPE_BLUE; t <= TRAINER_TYPE_KIERAN; t++) S.voucher_unlocks[t] = 1;
        S.voucher_unlocks[TRAINER_TYPE_KIERAN] = 0;   /* the last Champion: Blueberry is one short */
        eval(NULL);
        assert(!gc_achv_unlocked(&S, GC_ACHV_GRAND_TOUR) && !gc_achv_unlocked(&S, 79) && !gc_achv_unlocked(&S, GC_ACHV_REGION_FIRST + GC_REGION_BLUEBERRY));
        assert(gc_achv_progress_of(&S, GC_ACHV_GRAND_TOUR, &h, &n) && h == GC_REGION_COUNT - 1 && n == GC_REGION_COUNT);
        S.voucher_unlocks[TRAINER_TYPE_KIERAN] = 1;
        gc_achv_new all;
        eval(&all);
        assert(gc_achv_unlocked(&S, GC_ACHV_GRAND_TOUR) && gc_achv_unlocked(&S, 72) && gc_achv_unlocked(&S, 76) && gc_achv_unlocked(&S, 79));
        assert(S.n_eggs >= 1);

        /* a profile that beat them before the achievements existed gets them all at the first evaluation, once */
        {
            gc_achv_new again;
            assert(eval(&again) == 0 && again.n == 0);
        }

        /* the group survives a save (it keeps no counter of its own: the voucher bits are the data) */
        {
            static uint8_t buf[4 << 20];
            size_t sz = gc_system_save(&S, buf, sizeof buf);
            static gc_system loaded;
            const char *why = NULL;
            gc_system_init_defaults(&loaded);
            assert(sz && gc_system_load(&loaded, buf, sz, &why));
            for (int id = 68; id < GC_ACHV_COUNT; id++) assert(gc_achv_unlocked(&loaded, id) == gc_achv_unlocked(&S, id));
            assert(!memcmp(loaded.voucher_unlocks, S.voucher_unlocks, sizeof S.voucher_unlocks));
        }

        /* the region tables against run-core: a run meets one region's Elite Four and Champion, so the five trainers of every seed belong to
         * one table; every Elite Four member and Champion is in some region; every Gym Leader is in exactly one */
        {
            static gc_run run;
            static const int waves[5] = {CLASSIC_FIXED_BOSS_WAVES_ELITE_FOUR_1, CLASSIC_FIXED_BOSS_WAVES_ELITE_FOUR_2, CLASSIC_FIXED_BOSS_WAVES_ELITE_FOUR_3,
                                         CLASSIC_FIXED_BOSS_WAVES_ELITE_FOUR_4, CLASSIC_FIXED_BOSS_WAVES_CHAMPION};
            static bool seen_region[GC_REGION_COUNT], seen_type[400];
            for (int seed = 0; seed < 400; seed++) {
                char text[32];
                snprintf(text, sizeof text, "region-%d", seed);
                memset(&run, 0, sizeof run);
                gc_run_new(&run, GAME_MODES_CLASSIC, text, 31337);
                int t[5];
                for (int w = 0; w < 5; w++) {
                    t[w] = pr_run_fixed_e4_trainer(&run.run, waves[w]);
                    assert(t[w] > 0);
                    seen_type[t[w]] = true;
                }
                int fit = 0;
                for (int r = 0; r < GC_REGION_COUNT; r++) {
                    const gc_region *reg = gc_achv_region(r);
                    bool all_in = true;
                    for (int w = 0; w < 5; w++) {
                        bool in = false;
                        if (w < 4) {
                            for (int i = 0; reg->elite[i]; i++) in |= reg->elite[i] == t[w];
                        } else {
                            for (int i = 0; reg->champion[i]; i++) in |= reg->champion[i] == t[w];
                        }
                        all_in &= in;
                    }
                    if (all_in) { fit++; seen_region[r] = true; }
                }
                assert(fit >= 1);   /* Bruno is in two Elite Fours, but a Champion, a third member or a fourth tells them apart */
            }
            for (int r = 0; r < GC_REGION_COUNT; r++) assert(seen_region[r]);
            for (int t = TRAINER_TYPE_LORELEI; t <= TRAINER_TYPE_DRAYTON; t++) {
                bool in = false;
                for (int r = 0; r < GC_REGION_COUNT; r++) for (int i = 0; gc_achv_region(r)->elite[i]; i++) in |= gc_achv_region(r)->elite[i] == t;
                assert(in && seen_type[t]);   /* in a table, and a run really meets it */
            }
            for (int t = TRAINER_TYPE_BLUE; t <= TRAINER_TYPE_KIERAN; t++) {
                bool in = false;
                for (int r = 0; r < GC_REGION_COUNT; r++) for (int i = 0; gc_achv_region(r)->champion[i]; i++) in |= gc_achv_region(r)->champion[i] == t;
                assert(in);
            }
            for (int t = TRAINER_TYPE_BROCK; t <= TRAINER_TYPE_GRUSHA; t++) {
                int in = 0;
                for (int r = 0; r < GC_REGION_COUNT; r++) {
                    const gc_region *reg = gc_achv_region(r);
                    in += reg->gym_first && t >= reg->gym_first && t <= reg->gym_last;
                }
                assert(in == 1);
            }
        }
    }

    /* every achievement has a name, a description and a reward text; progress lines never exceed their need */
    fresh();
    for (int i = 0; i < GC_ACHV_COUNT; i++) {
        assert(gc_achv_defs[i].name[0] && gc_achv_defs[i].desc[0] && gc_achv_reward_name(&gc_achv_defs[i])[0]);
        uint32_t h, n;
        if (gc_achv_progress_of(&S, i, &h, &n)) assert(h <= n && n > 0);
    }

    puts("achv: all passed");
    return 0;
}

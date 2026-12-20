/* The custom achievements: see gc/achv.h. */
#include <stdio.h>

#include "internal.h"
#include "gc/achv.h"
#include "gc/gacha.h"

#define V(t, n) GC_AREW_VOUCHER, t, n
#define EGG(t) GC_AREW_EGG, t, 1
#define SHINY(t) GC_AREW_SHINY_EGG, t, 1
#define J GC_ACHV_GROUP_JOJO
#define RUN GC_ACHV_GROUP_RUNS
#define COL GC_ACHV_GROUP_COLLECTION
#define EGGS GC_ACHV_GROUP_EGGS
#define TR GC_ACHV_GROUP_TRAINERS
#define FB GC_ACHV_GROUP_FOOTBALL
/* Ids follow the list order: the first 17 challengers (GC_JOJO_*), then the sets and counts, ..., and from 100 the next 17 challengers. */
const gc_achv_def gc_achv_defs[GC_ACHV_COUNT] = {
    {"Eventually, He Stopped Thinking", "Defeat Kars.", J, V(GC_VOUCHER_REGULAR, 1)},
    {"Lesson 5: Complete", "Defeat Gyro Zeppeli.", J, V(GC_VOUCHER_REGULAR, 1)},
    {"Erased", "Defeat Diavolo.", J, V(GC_VOUCHER_REGULAR, 1)},
    {"Just Want a Quiet Life", "Defeat Yoshikage Kira.", J, V(GC_VOUCHER_REGULAR, 1)},
    {"Counting Prime Numbers", "Defeat Enrico Pucci.", J, V(GC_VOUCHER_REGULAR, 1)},
    {"Breaking Out of Stone Ocean", "Defeat Jolyne Cujoh.", J, V(GC_VOUCHER_REGULAR, 1)},
    {"Your Next Line Is...", "Defeat Joseph Joestar.", J, V(GC_VOUCHER_REGULAR, 1)},
    {"Good Grief", "Defeat Jotaro Kujo.", J, V(GC_VOUCHER_REGULAR, 1)},
    {"The World Stands Still", "Defeat DIO.", J, V(GC_VOUCHER_REGULAR, 1)},
    {"Truly a Reliable Guy", "Defeat Koichi Hirose.", J, V(GC_VOUCHER_REGULAR, 1)},
    {"Six Bullets, One Winner", "Defeat Guido Mista.", J, V(GC_VOUCHER_REGULAR, 1)},
    {"An Honorable Warrior's End", "Defeat Wamuu.", J, V(GC_VOUCHER_REGULAR, 1)},
    {"Cooling Down the Flame", "Defeat Esidisi.", J, V(GC_VOUCHER_REGULAR, 1)},
    {"Love Train Derailed", "Defeat Funny Valentine.", J, V(GC_VOUCHER_REGULAR, 1)},
    {"Silver Chariot Unarmored", "Defeat Jean Pierre Polnareff.", J, V(GC_VOUCHER_REGULAR, 1)},
    {"Iron Will, Empty Veins", "Defeat Risotto Nero.", J, V(GC_VOUCHER_REGULAR, 1)},
    {"Science Has Its Limits", "Defeat Rudolf von Stroheim.", J, V(GC_VOUCHER_REGULAR, 1)},
    {"The Pillar Men", "Defeat Kars, Wamuu and Esidisi.", J, V(GC_VOUCHER_PLUS, 1)},
    {"Battle Tendency", "Defeat Joseph, Caesar, Kars, Wamuu, Esidisi, Stroheim, Lisa Lisa, Santana and Straizo.", J, V(GC_VOUCHER_PLUS, 1)},
    {"Stardust Crusaders", "Defeat Jotaro, DIO, Polnareff, Kakyoin, Avdol, Vanilla Ice, Hol Horse, Iggy, Oingo & Boingo, Pet Shop, Mariah, Old Joseph and D'Arby (at his game or in a fight).", J, V(GC_VOUCHER_PLUS, 1)},
    {"Diamond Is Unbreakable", "Defeat Koichi, Kira, Josuke, Rohan, Shigechi, Okuyasu and Akira.", J, V(GC_VOUCHER_REGULAR, 2)},
    {"Golden Wind", "Defeat Diavolo, Mista, Risotto, Giorno, Bruno, Abbacchio, Narancia, Ghiaccio, Prosciutto & Pesci, Trish, Cioccolata & Secco, Mario Zucchero and Fugo.", J, V(GC_VOUCHER_PLUS, 1)},
    {"Stone Ocean", "Defeat Jolyne, Pucci, Weather Report, Hermes, F.F., Anasui, Johngalli A., Kenzou, Sports Maxx and Westwood.", J, V(GC_VOUCHER_REGULAR, 2)},
    {"Steel Ball Run", "Defeat Valentine, Gyro, Johnny, Sandman, Diego, Mountain Tim, Blackmore, Ringo, Steven & Lucy, Poco Loco and Hot Pants.", J, V(GC_VOUCHER_REGULAR, 2)},
    {"Five Faces", "Defeat 5 different challengers.", J, V(GC_VOUCHER_REGULAR, 2)},
    {"Ten Faces", "Defeat 10 different challengers.", J, V(GC_VOUCHER_PLUS, 1)},
    {"Every Face", "Defeat all 78 different challengers.", J, SHINY(2)},
    {"Hat Trick", "Defeat 3 challengers in one run.", J, V(GC_VOUCHER_REGULAR, 2)},
    {"Hundred Duels", "Win 100 challenger battles.", J, EGG(3)},
    {"Untouched", "Defeat a challenger without any of your Pokemon fainting.", J, V(GC_VOUCHER_PLUS, 1)},
    /* 30..43: the runs */
    {"Victor", "Win a Classic run.", RUN, V(GC_VOUCHER_PLUS, 1)},
    {"Five Victories", "Win 5 Classic runs.", RUN, V(GC_VOUCHER_PLUS, 1)},
    {"Ten Victories", "Win 10 Classic runs.", RUN, V(GC_VOUCHER_PREMIUM, 1)},
    {"Twenty-Five Victories", "Win 25 Classic runs.", RUN, EGG(3)},
    {"Fifty Victories", "Win 50 Classic runs.", RUN, SHINY(2)},
    {"Bizarre Victor", "Win a Classic (Bizarre) run.", RUN, V(GC_VOUCHER_PLUS, 1)},
    {"Bizarre Veteran", "Win 10 Classic (Bizarre) runs.", RUN, V(GC_VOUCHER_PREMIUM, 1)},
    {"Wave 50", "Reach wave 50 in a run.", RUN, V(GC_VOUCHER_REGULAR, 2)},
    {"Wave 100", "Reach wave 100 in a run.", RUN, V(GC_VOUCHER_PLUS, 1)},
    {"Wave 150", "Reach wave 150 in a run.", RUN, V(GC_VOUCHER_PREMIUM, 1)},
    {"Wave 190", "Reach wave 190 in a run.", RUN, EGG(2)},
    {"Fresh Faces", "Win a Classic run with six Pokemon that can still evolve.", RUN, V(GC_VOUCHER_PREMIUM, 1)},
    {"Lone Hero", "Win a Classic run in which only one Pokemon ever fought.", RUN, V(GC_VOUCHER_PREMIUM, 1)},
    {"Ball-Free", "Win a Classic run without throwing a Poke Ball.", RUN, V(GC_VOUCHER_PLUS, 1)},
    /* 44..59: the collection */
    {"Collector", "Catch 10 different species.", COL, V(GC_VOUCHER_REGULAR, 1)},
    {"Keen Collector", "Catch 50 different species.", COL, V(GC_VOUCHER_REGULAR, 2)},
    {"Seasoned Collector", "Catch 100 different species.", COL, V(GC_VOUCHER_PLUS, 1)},
    {"Master Collector", "Catch 250 different species.", COL, V(GC_VOUCHER_PREMIUM, 1)},
    {"Grand Collector", "Catch 500 different species.", COL, V(GC_VOUCHER_GOLDEN, 1)},
    {"Gotta Catch Them All", "Catch every species you can catch.", COL, EGG(3)},
    {"Something Shiny", "Catch your first shiny.", COL, V(GC_VOUCHER_REGULAR, 2)},
    {"Glittering Five", "Own shinies of 5 different species.", COL, V(GC_VOUCHER_PLUS, 1)},
    {"Glittering Twenty-Five", "Own shinies of 25 different species.", COL, SHINY(2)},
    {"Radiant", "Own a shiny of the rarest kind (tier 3).", COL, V(GC_VOUCHER_PREMIUM, 1)},
    {"Legend Hunter", "Catch your first legendary.", COL, V(GC_VOUCHER_REGULAR, 2)},
    {"Legend Chaser", "Catch 5 different legendaries.", COL, V(GC_VOUCHER_PLUS, 1)},
    {"All the Legends", "Catch every legendary you can catch.", COL, EGG(3)},
    {"Mythical Find", "Catch your first mythical.", COL, V(GC_VOUCHER_PLUS, 1)},
    {"Generation Complete", "Catch every species of one generation.", COL, V(GC_VOUCHER_PLUS, 1)},
    {"Complete Pokedex", "Catch every species of every generation.", COL, SHINY(2)},
    /* 60..67: the eggs */
    {"First Hatch", "Hatch an egg.", EGGS, V(GC_VOUCHER_REGULAR, 1)},
    {"Ten Hatches", "Hatch 10 eggs.", EGGS, V(GC_VOUCHER_REGULAR, 1)},
    {"Fifty Hatches", "Hatch 50 eggs.", EGGS, V(GC_VOUCHER_REGULAR, 2)},
    {"Hundred Hatches", "Hatch 100 eggs.", EGGS, V(GC_VOUCHER_PLUS, 1)},
    {"Five Hundred Hatches", "Hatch 500 eggs.", EGGS, V(GC_VOUCHER_PREMIUM, 1)},
    {"Epic Hatch", "Hatch an Epic egg.", EGGS, V(GC_VOUCHER_REGULAR, 2)},
    {"Legendary Hatch", "Hatch a Legendary egg.", EGGS, V(GC_VOUCHER_PLUS, 1)},
    {"Shiny Hatch", "Hatch a shiny from an egg.", EGGS, V(GC_VOUCHER_REGULAR, 2)},
    /* 68..90: the trainers (Gym Leaders, Elite Four, Champions, then a region at a time) */
    {"Gym Challenger", "Defeat a Gym Leader.", TR, V(GC_VOUCHER_REGULAR, 1)},
    {"Badge Collector", "Defeat 8 different Gym Leaders.", TR, V(GC_VOUCHER_REGULAR, 2)},
    {"Gym Veteran", "Defeat 25 different Gym Leaders.", TR, V(GC_VOUCHER_PLUS, 1)},
    {"Gym Master", "Defeat 50 different Gym Leaders.", TR, V(GC_VOUCHER_PREMIUM, 1)},
    {"Gym Legend", "Defeat every Gym Leader.", TR, V(GC_VOUCHER_GOLDEN, 1)},
    {"Elite Challenger", "Defeat an Elite Four member.", TR, V(GC_VOUCHER_REGULAR, 2)},
    {"Elite Squad", "Defeat 4 different Elite Four members.", TR, V(GC_VOUCHER_PLUS, 1)},
    {"Elite Veteran", "Defeat 16 different Elite Four members.", TR, V(GC_VOUCHER_PREMIUM, 1)},
    {"Elite Legend", "Defeat every Elite Four member.", TR, EGG(2)},
    {"Champion Slayer", "Defeat a Champion.", TR, V(GC_VOUCHER_PLUS, 1)},
    {"Champion Collector", "Defeat 5 different Champions.", TR, V(GC_VOUCHER_PREMIUM, 1)},
    {"Champion of Champions", "Defeat every Champion.", TR, EGG(2)},
    {"Kanto Conqueror", "Defeat every Gym Leader, Elite Four member and the Champion of Kanto.", TR, V(GC_VOUCHER_PREMIUM, 1)},
    {"Johto Conqueror", "Defeat every Gym Leader, Elite Four member and the Champion of Johto.", TR, V(GC_VOUCHER_PREMIUM, 1)},
    {"Hoenn Conqueror", "Defeat every Gym Leader, Elite Four member and the Champion of Hoenn.", TR, V(GC_VOUCHER_PREMIUM, 1)},
    {"Sinnoh Conqueror", "Defeat every Gym Leader, Elite Four member and the Champion of Sinnoh.", TR, V(GC_VOUCHER_PREMIUM, 1)},
    {"Unova Conqueror", "Defeat every Gym Leader, Elite Four member and the Champion of Unova.", TR, V(GC_VOUCHER_PREMIUM, 1)},
    {"Kalos Conqueror", "Defeat every Gym Leader, Elite Four member and the Champion of Kalos.", TR, V(GC_VOUCHER_PREMIUM, 1)},
    {"Alola Conqueror", "Defeat every Elite Four member and Champion of Alola (it has no Gym Leaders).", TR, V(GC_VOUCHER_PREMIUM, 1)},
    {"Galar Conqueror", "Defeat every Gym Leader, Elite Four member and the Champion of Galar.", TR, V(GC_VOUCHER_PREMIUM, 1)},
    {"Paldea Conqueror", "Defeat every Gym Leader, Elite Four member and the Champion of Paldea.", TR, V(GC_VOUCHER_PREMIUM, 1)},
    {"Blueberry Conqueror", "Defeat every Elite Four member and Champion of Blueberry (it has no Gym Leaders).", TR, V(GC_VOUCHER_PREMIUM, 1)},
    {"Grand Tour", "Conquer all 10 regions.", TR, EGG(2)},
    /* 91..99: the football playoffs */
    {"Kickoff", "Win a Football Playoffs match.", FB, V(GC_VOUCHER_REGULAR, 1)},
    {"Wild Card", "Win 10 Football Playoffs matches.", FB, V(GC_VOUCHER_PLUS, 1)},
    {"Playoff Regular", "Win 50 Football Playoffs matches.", FB, V(GC_VOUCHER_PREMIUM, 1)},
    {"League Legend", "Win 200 Football Playoffs matches.", FB, EGG(2)},
    {"Football Champion", "Win the Football Playoffs title.", FB, V(GC_VOUCHER_PLUS, 1)},
    {"Dynasty", "Win the Football Playoffs title 3 times.", FB, V(GC_VOUCHER_PREMIUM, 1)},
    {"Hall of Famer", "Win the Football Playoffs title 10 times.", FB, V(GC_VOUCHER_GOLDEN, 1)},
    {"Shutout", "Win a Football Playoffs match without conceding a point.", FB, V(GC_VOUCHER_REGULAR, 2)},
    {"Blowout", "Win a Football Playoffs match by 21 points or more.", FB, V(GC_VOUCHER_REGULAR, 2)},
    /* 100..116: the second batch of challengers (GC_JOJO_CAESAR..GC_JOJO_GIORNO), in table order */
    {"Popping the Bubble", "Defeat Caesar Zeppeli.", J, V(GC_VOUCHER_REGULAR, 1)},
    {"Deflecting the Emerald Splash", "Defeat Noriaki Kakyoin.", J, V(GC_VOUCHER_REGULAR, 1)},
    {"Yes, I Am!", "Defeat Muhammad Avdol.", J, V(GC_VOUCHER_REGULAR, 1)},
    {"Out of the Dark Void", "Defeat Vanilla Ice.", J, V(GC_VOUCHER_REGULAR, 1)},
    {"Always the Number Two", "Defeat Hol Horse.", J, V(GC_VOUCHER_REGULAR, 1)},
    {"The Fool's Final Stand", "Defeat Iggy.", J, V(GC_VOUCHER_REGULAR, 1)},
    {"Volare Via!", "Defeat Narancia Ghirga.", J, V(GC_VOUCHER_REGULAR, 1)},
    {"Arrivederci", "Defeat Bruno Bucciarati.", J, V(GC_VOUCHER_REGULAR, 1)},
    {"Rewinding the Tape", "Defeat Leone Abbacchio.", J, V(GC_VOUCHER_REGULAR, 1)},
    {"Clearing the Storm", "Defeat Weather Report.", J, V(GC_VOUCHER_REGULAR, 1)},
    {"Standing Tall Once More", "Defeat Johnny Joestar.", J, V(GC_VOUCHER_REGULAR, 1)},
    {"Running Against the Wind", "Defeat Sandman.", J, V(GC_VOUCHER_REGULAR, 1)},
    {"Extinct Before Breakfast", "Defeat Diego Brando.", J, V(GC_VOUCHER_REGULAR, 1)},
    {"Reaping the Harvest", "Defeat Shigechi.", J, V(GC_VOUCHER_REGULAR, 1)},
    {"Don't Insult the Hair", "Defeat Josuke Higashikata.", J, V(GC_VOUCHER_REGULAR, 1)},
    {"Heaven's Door Slammed Shut", "Defeat Rohan Kishibe.", J, V(GC_VOUCHER_REGULAR, 1)},
    {"I Have a Dream", "Defeat Giorno Giovanna.", J, V(GC_VOUCHER_REGULAR, 1)},
    /* 117: listed between Ten Faces and Every Face (gc_achv_order), now that "every" is 34 */
    {"Twenty Faces", "Defeat 20 different challengers.", J, V(GC_VOUCHER_PREMIUM, 1)},
    /* 118..151: the same 34 challengers beaten with none of the party fainted in the battle, in table order (GC_ACHV_FLAWLESS_FIRST + index) */
    {"Beyond the Ultimate Lifeform", "Defeat Kars without any of your Pokemon fainting in the battle.", J, V(GC_VOUCHER_REGULAR, 2)},
    {"Golden Ratio", "Defeat Gyro Zeppeli without any of your Pokemon fainting in the battle.", J, V(GC_VOUCHER_REGULAR, 2)},
    {"King Crimson's Final Skip", "Defeat Diavolo without any of your Pokemon fainting in the battle.", J, V(GC_VOUCHER_REGULAR, 2)},
    {"Another One Bites the Dust", "Defeat Yoshikage Kira without any of your Pokemon fainting in the battle.", J, V(GC_VOUCHER_REGULAR, 2)},
    {"Do You Believe in Perfection", "Defeat Enrico Pucci without any of your Pokemon fainting in the battle.", J, V(GC_VOUCHER_REGULAR, 2)},
    {"Not a Single Thread Snapped", "Defeat Jolyne Cujoh without any of your Pokemon fainting in the battle.", J, V(GC_VOUCHER_REGULAR, 2)},
    {"Outsmarting the Outsmarter", "Defeat Joseph Joestar without any of your Pokemon fainting in the battle.", J, V(GC_VOUCHER_REGULAR, 2)},
    {"Didn't Even Need to Stop Time", "Defeat Jotaro Kujo without any of your Pokemon fainting in the battle.", J, V(GC_VOUCHER_REGULAR, 2)},
    {"The World Couldn't Touch You", "Defeat DIO without any of your Pokemon fainting in the battle.", J, V(GC_VOUCHER_REGULAR, 2)},
    {"Three Freeze, Zero Falls", "Defeat Koichi Hirose without any of your Pokemon fainting in the battle.", J, V(GC_VOUCHER_REGULAR, 2)},
    {"Definitely Not Number Four", "Defeat Guido Mista without any of your Pokemon fainting in the battle.", J, V(GC_VOUCHER_REGULAR, 2)},
    {"Unscathed by the Divine Sandstorm", "Defeat Wamuu without any of your Pokemon fainting in the battle.", J, V(GC_VOUCHER_REGULAR, 2)},
    {"Not Even a Single Tear Shed", "Defeat Esidisi without any of your Pokemon fainting in the battle.", J, V(GC_VOUCHER_REGULAR, 2)},
    {"Taking the First Napkin", "Defeat Funny Valentine without any of your Pokemon fainting in the battle.", J, V(GC_VOUCHER_REGULAR, 2)},
    {"En Garde, Untouched", "Defeat Jean Pierre Polnareff without any of your Pokemon fainting in the battle.", J, V(GC_VOUCHER_REGULAR, 2)},
    {"No Iron Lost in Battle", "Defeat Risotto Nero without any of your Pokemon fainting in the battle.", J, V(GC_VOUCHER_REGULAR, 2)},
    {"Better Than German Engineering", "Defeat Rudolf von Stroheim without any of your Pokemon fainting in the battle.", J, V(GC_VOUCHER_REGULAR, 2)},
    {"Unbroken Hamon Spirit", "Defeat Caesar Zeppeli without any of your Pokemon fainting in the battle.", J, V(GC_VOUCHER_REGULAR, 2)},
    {"20-Meter Radius, Zero Hits", "Defeat Noriaki Kakyoin without any of your Pokemon fainting in the battle.", J, V(GC_VOUCHER_REGULAR, 2)},
    {"Unburned by Magician's Red", "Defeat Muhammad Avdol without any of your Pokemon fainting in the battle.", J, V(GC_VOUCHER_REGULAR, 2)},
    {"Nothing Erased Today", "Defeat Vanilla Ice without any of your Pokemon fainting in the battle.", J, V(GC_VOUCHER_REGULAR, 2)},
    {"Faster Than the Emperor", "Defeat Hol Horse without any of your Pokemon fainting in the battle.", J, V(GC_VOUCHER_REGULAR, 2)},
    {"Not Worth Your Coffee Gum", "Defeat Iggy without any of your Pokemon fainting in the battle.", J, V(GC_VOUCHER_REGULAR, 2)},
    {"Off the Radar Completely", "Defeat Narancia Ghirga without any of your Pokemon fainting in the battle.", J, V(GC_VOUCHER_REGULAR, 2)},
    {"Zipped Up", "Defeat Bruno Bucciarati without any of your Pokemon fainting in the battle.", J, V(GC_VOUCHER_REGULAR, 2)},
    {"Flawless Replay", "Defeat Leone Abbacchio without any of your Pokemon fainting in the battle.", J, V(GC_VOUCHER_REGULAR, 2)},
    {"Not a Single Frog Fell", "Defeat Weather Report without any of your Pokemon fainting in the battle.", J, V(GC_VOUCHER_REGULAR, 2)},
    {"Infinite Rotation", "Defeat Johnny Joestar without any of your Pokemon fainting in the battle.", J, V(GC_VOUCHER_REGULAR, 2)},
    {"In a Flawless Way", "Defeat Sandman without any of your Pokemon fainting in the battle.", J, V(GC_VOUCHER_REGULAR, 2)},
    {"Not so Scary Monsters", "Defeat Diego Brando without any of your Pokemon fainting in the battle.", J, V(GC_VOUCHER_REGULAR, 2)},
    {"Not a Single Coin Dropped", "Defeat Shigechi without any of your Pokemon fainting in the battle.", J, V(GC_VOUCHER_REGULAR, 2)},
    {"Nothing Left to Fix", "Defeat Josuke Higashikata without any of your Pokemon fainting in the battle.", J, V(GC_VOUCHER_REGULAR, 2)},
    {"I Refuse", "Defeat Rohan Kishibe without any of your Pokemon fainting in the battle.", J, V(GC_VOUCHER_REGULAR, 2)},
    {"Primo Mafioso", "Defeat Giorno Giovanna without any of your Pokemon fainting in the battle.", J, V(GC_VOUCHER_REGULAR, 2)},
    /* 152: lorenzo 2026-11-18, one achievement for beating D'Arby at either wager; his reward is two Regular vouchers */
    {"Gambler's Downfall", "Beat D'Arby the Gambler at Soul Poker.", RUN, V(GC_VOUCHER_REGULAR, 2)},
    {"Debt Paid in Full", "Win your Pokemon back from D'Arby the Gambler.", RUN, V(GC_VOUCHER_REGULAR, 2)},   /* lorenzo's title; the Flawless JoJo reward */
    /* 154..: the third batch (lorenzo 2026-11-22), "Defeat X" then "Flawless X" for each challenger in table order (GC_ACHV_JOJO3_FIRST) */
    {"It's Pronounced Venezia!", "Defeat Ghiaccio.", J, V(GC_VOUCHER_REGULAR, 1)},
    {"Absolute Zero Casualties", "Defeat Ghiaccio without any of your Pokemon fainting in the battle.", J, V(GC_VOUCHER_REGULAR, 2)},
    {"Cut the Line, Beat the Heat", "Defeat Prosciutto & Pesci.", J, V(GC_VOUCHER_REGULAR, 1)},
    {"Not a Scratch, Not a Wrinkle", "Defeat Prosciutto & Pesci without any of your Pokemon fainting in the battle.", J, V(GC_VOUCHER_REGULAR, 2)},
    {"Weathered the November Storm", "Defeat Jodio Joestar.", J, V(GC_VOUCHER_REGULAR, 1)},
    {"Not a Drop, Not a Dime", "Defeat Jodio Joestar without any of your Pokemon fainting in the battle.", J, V(GC_VOUCHER_REGULAR, 2)},
    {"Beyond the Sunlight Yellow Overdrive", "Defeat Jonathan Joestar.", J, V(GC_VOUCHER_REGULAR, 1)},
    {"Unscathed by the Sunlight's Ripple", "Defeat Jonathan Joestar without any of your Pokemon fainting in the battle.", J, V(GC_VOUCHER_REGULAR, 2)},
    {"Broke the Flow of Calamity", "Defeat Tooru.", J, V(GC_VOUCHER_REGULAR, 1)},
    {"We Went Beyond the Logic of This World", "Defeat Tooru without any of your Pokemon fainting in the battle.", J, V(GC_VOUCHER_REGULAR, 2)},
    /* 164..165: Jobin's beetle duel (lorenzo 2026-11-23): his titles; the rewards are the normal and the Flawless JoJo ones. The conditions' wording is the author's. */
    {"Not quite a lamborghini gallardo, but it will do", "Beat Jobin in the beetle duel.", RUN, V(GC_VOUCHER_REGULAR, 1)},
    {"cheated and got away with it", "Beat Jobin's team after he catches you cheating.", RUN, V(GC_VOUCHER_REGULAR, 2)},
    /* 166..: the fourth batch (lorenzo 2026-11-23), after Jobin's two: "Defeat X" then "Flawless X" in table order (GC_ACHV_JOJO4_FIRST) */
    {"Not as Dumb as He Looks", "Defeat Okuyasu Nijimura.", J, V(GC_VOUCHER_REGULAR, 1)},
    {"He Couldn't Erase a Single Thing", "Defeat Okuyasu Nijimura without any of your Pokemon fainting in the battle.", J, V(GC_VOUCHER_REGULAR, 2)},
    /* 168: the JoJolion Part set (lorenzo 2026-11-23: Tooru, Jobin and Josuke "Gappy" Higashikata; Gappy joined with the fifth batch, 2026-11-29).
     * Jobin counts when he is beaten at either of his two, like D'Arby. Name and reward follow the other Part sets; they are the author's. */
    {"JoJolion", "Defeat Tooru, Gappy, Tamaki Damo, Joshu, Norisuke, Yasuho and Kei Nijimura, and beat Jobin in the beetle duel or in a fight.", J, V(GC_VOUCHER_PLUS, 1)},
    /* 169..182: the fifth batch (lorenzo 2026-11-29, his titles), "Defeat X" then "Flawless X" in table order (GC_ACHV_JOJO5_FIRST) */
    {"Double or Nothing", "Defeat Hermes Costello.", J, V(GC_VOUCHER_REGULAR, 1)},
    {"Undivided Victory", "Defeat Hermes Costello without any of your Pokemon fainting in the battle.", J, V(GC_VOUCHER_REGULAR, 2)},
    {"Speedwagon Withdraws Coolly", "Defeat Robert E. O. Speedwagon.", J, V(GC_VOUCHER_REGULAR, 1)},
    {"Even Speedwagon Is Afraid!", "Defeat Robert E. O. Speedwagon without any of your Pokemon fainting in the battle.", J, V(GC_VOUCHER_REGULAR, 2)},
    {"Colony Collapse", "Defeat F.F.", J, V(GC_VOUCHER_REGULAR, 1)},
    {"Not a Drop Spilled", "Defeat F.F. without any of your Pokemon fainting in the battle.", J, V(GC_VOUCHER_REGULAR, 2)},
    {"Diving Too Deep", "Defeat Narciso Anasui.", J, V(GC_VOUCHER_REGULAR, 1)},
    {"Unbreakable Surface", "Defeat Narciso Anasui without any of your Pokemon fainting in the battle.", J, V(GC_VOUCHER_REGULAR, 2)},
    {"End of the Rope", "Defeat Mountain Tim.", J, V(GC_VOUCHER_REGULAR, 1)},
    {"Oh! Lonesome Victor", "Defeat Mountain Tim without any of your Pokemon fainting in the battle.", J, V(GC_VOUCHER_REGULAR, 2)},
    {"Wannabe No More", "Defeat Trish Una.", J, V(GC_VOUCHER_REGULAR, 1)},
    {"Too Tough to Soften", "Defeat Trish Una without any of your Pokemon fainting in the battle.", J, V(GC_VOUCHER_REGULAR, 2)},
    {"Equivalent Exchange", "Defeat Josuke \"Gappy\" Higashikata.", J, V(GC_VOUCHER_REGULAR, 1)},
    {"Go Beyond Perfection", "Defeat Josuke \"Gappy\" Higashikata without any of your Pokemon fainting in the battle.", J, V(GC_VOUCHER_REGULAR, 2)},
    /* 183: the Phantom Blood Part set (lorenzo 2026-11-29: Jonathan and Speedwagon); the reward is the one of the other two-to-three-member sets */
    {"Phantom Blood", "Defeat Jonathan, Speedwagon, Tarkus & Bruford and Zeppeli.", J, V(GC_VOUCHER_REGULAR, 2)},
    /* 184, 185: Howler (lorenzo 2026-11-30, his titles), "Defeat X" then "Flawless X" (GC_ACHV_JOJO6_FIRST) */
    {"Eclipse of an Empire", "Defeat Howler.", J, V(GC_VOUCHER_REGULAR, 1)},
    {"All Howl, No Bite", "Defeat Howler without any of your Pokemon fainting in the battle.", J, V(GC_VOUCHER_REGULAR, 2)},
    /* 186, 187: Cioccolata & Secco (lorenzo 2026-11-30, his titles) */
    {"Good Boy, Bad Medicine", "Defeat Cioccolata & Secco.", J, V(GC_VOUCHER_REGULAR, 1)},
    {"No One Went Under", "Defeat Cioccolata & Secco without any of your Pokemon fainting in the battle.", J, V(GC_VOUCHER_REGULAR, 2)},
    /* 188: The JoJoLands Part set (lorenzo 2026-11-30: Jodio and Howler, Dragona to follow); the reward is the one of the other two-member sets */
    {"The JoJoLands", "Defeat Jodio, Howler, Dragona and Paco Laburantes.", J, V(GC_VOUCHER_REGULAR, 2)},
    /* 189, 190: Oingo & Boingo (lorenzo 2026-11-29, his titles), "Defeat X" then "Flawless X" (GC_ACHV_JOJO7_FIRST) */
    {"100% Accurate!", "Defeat Oingo & Boingo.", J, V(GC_VOUCHER_REGULAR, 1)},
    {"Defying the Prophecy", "Defeat Oingo & Boingo without any of your Pokemon fainting in the battle.", J, V(GC_VOUCHER_REGULAR, 2)},
    /* 191, 192: DIO Over Heaven (lorenzo 2026-11-30, his titles; the rewards are the normal and the Flawless JoJo ones) */
    {"Dethroned Over Heaven", "Defeat DIO Over Heaven.", J, V(GC_VOUCHER_REGULAR, 1)},
    {"Untouched by the Overwrite", "Defeat DIO Over Heaven without any of your Pokemon fainting in the battle.", J, V(GC_VOUCHER_REGULAR, 2)},
    /* 193, 194: Blackmore (lorenzo 2026-12-01, his titles; Steel Ball Run; the normal and the Flawless JoJo rewards) */
    {"End of the Rainbow", "Defeat Blackmore.", J, V(GC_VOUCHER_REGULAR, 1)},
    {"Between the Raindrops", "Defeat Blackmore without any of your Pokemon fainting in the battle.", J, V(GC_VOUCHER_REGULAR, 2)},
    /* 195, 196: Tarkus & Bruford (lorenzo 2026-12-01, his titles; Phantom Blood; the normal and the Flawless JoJo rewards) */
    {"Dark Knights Laid to Rest", "Defeat Tarkus & Bruford.", J, V(GC_VOUCHER_REGULAR, 1)},
    {"Untouched by Blade and Chain", "Defeat Tarkus & Bruford without any of your Pokemon fainting in the battle.", J, V(GC_VOUCHER_REGULAR, 2)},
    /* 197, 198: Akira Otoishi (lorenzo 2026-12-02, his titles; Diamond Is Unbreakable; the normal and the Flawless JoJo rewards) */
    {"Cut the Power Chord", "Defeat Akira Otoishi & Red Hot Chili Pepper.", J, V(GC_VOUCHER_REGULAR, 1)},
    {"Unplugged & Untouched", "Defeat Akira Otoishi & Red Hot Chili Pepper without any of your Pokemon fainting in the battle.", J, V(GC_VOUCHER_REGULAR, 2)},
    /* 199, 200: Will A. Zeppeli (lorenzo 2026-12-02, his titles; Phantom Blood) */
    {"Deep Pass Overdrive", "Defeat Will A. Zeppeli.", J, V(GC_VOUCHER_REGULAR, 1)},
    {"The Greatness of Courage", "Defeat Will A. Zeppeli without any of your Pokemon fainting in the battle.", J, V(GC_VOUCHER_REGULAR, 2)},
    /* 201, 202: Ringo Roadagain (lorenzo 2026-12-02, his titles; Steel Ball Run; the normal and the Flawless JoJo rewards) */
    {"Welcome to the True Man's World", "Defeat Ringo Roadagain & Mandom.", J, V(GC_VOUCHER_REGULAR, 1)},
    {"Outdrew Mandom", "Defeat Ringo Roadagain & Mandom without any of your Pokemon fainting in the battle.", J, V(GC_VOUCHER_REGULAR, 2)},
    /* 203, 204: Johngalli A. (lorenzo 2026-12-02, his titles; Stone Ocean) */
    {"Enemy Sniper Down!", "Defeat Johngalli A.", J, V(GC_VOUCHER_REGULAR, 1)},
    {"Dodged Every Ricochet", "Defeat Johngalli A. without any of your Pokemon fainting in the battle.", J, V(GC_VOUCHER_REGULAR, 2)},
    /* 205, 206: Lisa Lisa (lorenzo 2026-12-02, his titles; Battle Tendency) */
    {"A Masterpiece of the Ripple", "Defeat Lisa Lisa.", J, V(GC_VOUCHER_REGULAR, 1)},
    {"Final Trial of Air Supplena Island", "Defeat Lisa Lisa without any of your Pokemon fainting in the battle.", J, V(GC_VOUCHER_REGULAR, 2)},
    /* 207, 208: Pet Shop (lorenzo 2026-12-02, his titles; Stardust Crusaders) */
    {"Past the Gatekeeper of DIO's Mansion", "Defeat Pet Shop.", J, V(GC_VOUCHER_REGULAR, 1)},
    {"Stray Over Falcon", "Defeat Pet Shop without any of your Pokemon fainting in the battle.", J, V(GC_VOUCHER_REGULAR, 2)},
    /* 209, 210: Tamaki Damo (lorenzo 2026-12-06, his titles; JoJolion) */
    {"Vitamin C Deficiency", "Defeat Tamaki Damo.", J, V(GC_VOUCHER_REGULAR, 1)},
    {"Not one Fingerprint", "Defeat Tamaki Damo without any of your Pokemon fainting in the battle.", J, V(GC_VOUCHER_REGULAR, 2)},
    /* 211, 212: Dragona Joestar (lorenzo 2026-12-06, his titles; The JOJOLands) */
    {"Not So Smooth Operator", "Defeat Dragona Joestar.", J, V(GC_VOUCHER_REGULAR, 1)},
    {"Nothing Out of Place", "Defeat Dragona Joestar without any of your Pokemon fainting in the battle.", J, V(GC_VOUCHER_REGULAR, 2)},
    /* 213, 214: Joshu Higashikata (lorenzo 2026-12-06, his titles; JoJolion) */
    {"A Few Screws Loose", "Defeat Joshu Higashikata.", J, V(GC_VOUCHER_REGULAR, 1)},
    {"Factory Sealed", "Defeat Joshu Higashikata without any of your Pokemon fainting in the battle.", J, V(GC_VOUCHER_REGULAR, 2)},
    /* 215, 216: Norisuke Higashikata (lorenzo 2026-12-06, his titles; JoJolion) */
    {"Bitter Harvest", "Defeat Norisuke Higashikata.", J, V(GC_VOUCHER_REGULAR, 1)},
    {"Freshly Picked", "Defeat Norisuke Higashikata without any of your Pokemon fainting in the battle.", J, V(GC_VOUCHER_REGULAR, 2)},
    /* 217, 218: Mariah (lorenzo 2026-12-06, his titles; Stardust Crusaders) */
    {"Unplugged", "Defeat Mariah.", J, V(GC_VOUCHER_REGULAR, 1)},
    {"Perfectly Grounded", "Defeat Mariah without any of your Pokemon fainting in the battle.", J, V(GC_VOUCHER_REGULAR, 2)},
    /* 219, 220: Kenzou (lorenzo 2026-12-06, his titles; Stone Ocean) */
    {"Broken Compass", "Defeat Kenzou.", J, V(GC_VOUCHER_REGULAR, 1)},
    {"Death's Blind Spot", "Defeat Kenzou without any of your Pokemon fainting in the battle.", J, V(GC_VOUCHER_REGULAR, 2)},
    /* 221, 222: Steven & Lucy Steel (lorenzo 2026-12-06, his titles; Steel Ball Run) */
    {"Beyond the Horizon of Steel", "Defeat Steven & Lucy Steel.", J, V(GC_VOUCHER_REGULAR, 1)},
    {"Unbroken on the Track", "Defeat Steven & Lucy Steel without any of your Pokemon fainting in the battle.", J, V(GC_VOUCHER_REGULAR, 2)},
    /* 223, 224: Sports Maxx (lorenzo 2026-12-06, his titles; Stone Ocean) */
    {"Putting the Unseen to Rest", "Defeat Sports Maxx.", J, V(GC_VOUCHER_REGULAR, 1)},
    {"Limp Bizkit goes Hungry", "Defeat Sports Maxx without any of your Pokemon fainting in the battle.", J, V(GC_VOUCHER_REGULAR, 2)},
    /* 225, 226: Old Joseph Joestar (lorenzo 2026-12-06, his titles; Stardust Crusaders) */
    {"Hermit's Last Snapshot", "Defeat Old Joseph Joestar.", J, V(GC_VOUCHER_REGULAR, 1)},
    {"OH MY GOD!", "Defeat Old Joseph Joestar without any of your Pokemon fainting in the battle.", J, V(GC_VOUCHER_REGULAR, 2)},
    /* 227, 228: Yasuho Hirose (lorenzo 2026-12-08, his titles; JoJolion) */
    {"Signal Lost", "Defeat Yasuho Hirose.", J, V(GC_VOUCHER_REGULAR, 1)},
    {"Optimal Route", "Defeat Yasuho Hirose without any of your Pokemon fainting in the battle.", J, V(GC_VOUCHER_REGULAR, 2)},
    /* 229, 230: Mario Zucchero (lorenzo 2026-12-08, his titles; Golden Wind) */
    {"Pressure Drop", "Defeat Mario Zucchero.", J, V(GC_VOUCHER_REGULAR, 1)},
    {"Vocal Percussion", "Defeat Mario Zucchero without any of your Pokemon fainting in the battle.", J, V(GC_VOUCHER_REGULAR, 2)},
    /* 231, 232: Poco Loco (lorenzo 2026-12-08, his titles; Steel Ball Run) */
    {"Luck Runs Dry", "Defeat Poco Loco.", J, V(GC_VOUCHER_REGULAR, 1)},
    {"Loaded Dice", "Defeat Poco Loco without any of your Pokemon fainting in the battle.", J, V(GC_VOUCHER_REGULAR, 2)},
    /* 233, 234: Hot Pants (lorenzo 2026-12-08, his titles; Steel Ball Run) */
    {"Penance Paid", "Defeat Hot Pants.", J, V(GC_VOUCHER_REGULAR, 1)},
    {"Immaculate Victory", "Defeat Hot Pants without any of your Pokemon fainting in the battle.", J, V(GC_VOUCHER_REGULAR, 2)},
    /* 235, 236: Pannacotta Fugo (lorenzo 2026-12-08, his titles; Golden Wind) */
    {"Cleared the Haze", "Defeat Pannacotta Fugo.", J, V(GC_VOUCHER_REGULAR, 1)},
    {"Zero Exposure", "Defeat Pannacotta Fugo without any of your Pokemon fainting in the battle.", J, V(GC_VOUCHER_REGULAR, 2)},
    /* 237, 238: Santana (lorenzo 2026-12-08, his titles; Battle Tendency) */
    {"Back to Stone", "Defeat Santana.", J, V(GC_VOUCHER_REGULAR, 1)},
    {"Top of the Food Chain", "Defeat Santana without any of your Pokemon fainting in the battle.", J, V(GC_VOUCHER_REGULAR, 2)},
    /* 239, 240: Viviano Westwood (lorenzo 2026-12-08, his titles; Stone Ocean) */
    {"Burned Up on Reentry", "Defeat Viviano Westwood.", J, V(GC_VOUCHER_REGULAR, 1)},
    {"Every Bone Intact", "Defeat Viviano Westwood without any of your Pokemon fainting in the battle.", J, V(GC_VOUCHER_REGULAR, 2)},
    /* 241, 242: Straizo (lorenzo 2026-12-19, his titles; Battle Tendency) */
    {"Withered Before Dawn", "Defeat Straizo.", J, V(GC_VOUCHER_REGULAR, 1)},
    {"Sunlight, Unbroken", "Defeat Straizo without any of your Pokemon fainting in the battle.", J, V(GC_VOUCHER_REGULAR, 2)},
    /* 243, 244: Kei Nijimura (lorenzo 2026-12-19, his titles; JoJolion) */
    {"Frost on the Threshold", "Defeat Kei Nijimura.", J, V(GC_VOUCHER_REGULAR, 1)},
    {"Dismissed Without a Stain", "Defeat Kei Nijimura without any of your Pokemon fainting in the battle.", J, V(GC_VOUCHER_REGULAR, 2)},
    /* 245, 246: Paco Laburantes (lorenzo 2026-12-19, his titles; The JoJoLands) */
    {"Empty Pockets, Sore Knuckles", "Defeat Paco Laburantes.", J, V(GC_VOUCHER_REGULAR, 1)},
    {"Hands Off the Safe", "Defeat Paco Laburantes without any of your Pokemon fainting in the battle.", J, V(GC_VOUCHER_REGULAR, 2)},
};
#undef J
#undef RUN
#undef COL
#undef EGGS
#undef TR
#undef FB

/* The beaten challengers are a 128-bit mask kept in four 32-bit fields of the profile (jojo_beaten, jojo_beaten_hi, jojo_beaten_x[0..1]);
 * a table longer than 128 cannot be held. */
typedef char gc_jojo_count_fits_the_mask[GC_JOJO_COUNT <= 128 ? 1 : -1];
typedef struct { uint64_t w[2]; } jmask;
static jmask jm_words(uint32_t a, uint32_t b, uint32_t c, uint32_t d)
{
    jmask m = {{(uint64_t)a | (uint64_t)b << 32, (uint64_t)c | (uint64_t)d << 32}};
    /* the characters of the table only: a bit for a character a build does not have (a profile from a later build) counts for nothing */
    for (int i = GC_JOJO_COUNT; i < 128; i++) m.w[i >> 6] &= ~(1ull << (i & 63));
    return m;
}
static bool jm_has(jmask m, int i) { return i >= 0 && i < 128 && (m.w[i >> 6] >> (i & 63) & 1ull) != 0; }
static jmask beaten_mask(const gc_achv_progress *a) { return jm_words(a->jojo_beaten, a->jojo_beaten_hi, a->jojo_beaten_x[0], a->jojo_beaten_x[1]); }
static jmask clean_mask(const gc_achv_progress *a) { return jm_words(a->jojo_clean_mask, a->jojo_clean_mask_hi, a->jojo_clean_mask_x[0], a->jojo_clean_mask_x[1]); }
static void set_bit(uint32_t *w0, uint32_t *w1, uint32_t *x, int i)
{
    if (i < 32) *w0 |= 1u << i;
    else if (i < 64) *w1 |= 1u << (i - 32);
    else x[(i - 64) >> 5] |= 1u << ((i - 64) & 31);
}

/* the third, fourth and later batches: a "Defeat X" id and the "Flawless X" after it, per challenger. Jobin's two (164, 165) sit between the third batch
 * and Okuyasu's pair (166, 167), and the JoJolion set (168) between Okuyasu's pair and the challengers after him (from 169). */
static int pair_id(int jojo)
{
    if (jojo < GC_JOJO_OKUYASU) return GC_ACHV_JOJO3_FIRST + 2 * (jojo - GC_JOJO_GHIACCIO);
    if (jojo == GC_JOJO_OKUYASU) return GC_ACHV_JOJO4_FIRST;
    if (jojo < GC_JOJO_HOWLER) return GC_ACHV_JOJO5_FIRST + 2 * (jojo - GC_JOJO_OKUYASU - 1);
    if (jojo < GC_JOJO_OINGO) return GC_ACHV_JOJO6_FIRST + 2 * (jojo - GC_JOJO_HOWLER);
    return GC_ACHV_JOJO7_FIRST + 2 * (jojo - GC_JOJO_OINGO);
}

/* the challenger whose pair holds an id of the third or fourth batch, or -1 */
static int pair_of_id(int id)
{
    if (id >= GC_ACHV_JOJO3_FIRST && id < GC_ACHV_JOJO3_FIRST + 2 * (GC_JOJO_OKUYASU - GC_JOJO_GHIACCIO)) return GC_JOJO_GHIACCIO + (id - GC_ACHV_JOJO3_FIRST) / 2;
    if (id >= GC_ACHV_JOJO4_FIRST && id < GC_ACHV_JOJO4_FIRST + 2) return GC_JOJO_OKUYASU + (id - GC_ACHV_JOJO4_FIRST) / 2;
    if (id >= GC_ACHV_JOJO5_FIRST && id < GC_ACHV_JOJO5_FIRST + 2 * (GC_JOJO_HOWLER - GC_JOJO_OKUYASU - 1)) return GC_JOJO_OKUYASU + 1 + (id - GC_ACHV_JOJO5_FIRST) / 2;
    if (id >= GC_ACHV_JOJO6_FIRST && id < GC_ACHV_JOJO6_FIRST + 2 * (GC_JOJO_OINGO - GC_JOJO_HOWLER)) return GC_JOJO_HOWLER + (id - GC_ACHV_JOJO6_FIRST) / 2;
    if (id >= GC_ACHV_JOJO7_FIRST && id < GC_ACHV_JOJO7_FIRST + 2 * (GC_JOJO_COUNT - GC_JOJO_OINGO)) return GC_JOJO_OINGO + (id - GC_ACHV_JOJO7_FIRST) / 2;
    return -1;
}

int gc_achv_jojo_id(int jojo)
{
    if (jojo < 0 || jojo >= GC_JOJO_COUNT) return -1;
    if (jojo >= GC_JOJO_GHIACCIO) return pair_id(jojo);
    return jojo < GC_JOJO_CAESAR ? jojo : GC_ACHV_JOJO2_FIRST + (jojo - GC_JOJO_CAESAR);
}

int gc_achv_flawless_id(int jojo)
{
    if (jojo < 0 || jojo >= GC_JOJO_COUNT) return -1;
    return jojo >= GC_JOJO_GHIACCIO ? pair_id(jojo) + 1 : GC_ACHV_FLAWLESS_FIRST + jojo;
}

/* the challenger an achievement id is the "Flawless X" of, or -1 */
static int flawless_of_id(int id)
{
    const int j = pair_of_id(id);
    if (j >= 0) return id == pair_id(j) + 1 ? j : -1;
    return id >= GC_ACHV_FLAWLESS_FIRST && id < GC_ACHV_FLAWLESS_FIRST + GC_JOJO_GHIACCIO ? id - GC_ACHV_FLAWLESS_FIRST : -1;
}

/* the challenger an achievement id is the "Defeat X" of, or -1 */
static int jojo_of_id(int id)
{
    if (id >= 0 && id < GC_JOJO_CAESAR) return id;
    if (id >= GC_ACHV_JOJO2_FIRST && id < GC_ACHV_JOJO2_FIRST + (GC_JOJO_GHIACCIO - GC_JOJO_CAESAR)) return GC_JOJO_CAESAR + (id - GC_ACHV_JOJO2_FIRST);
    const int j = pair_of_id(id);
    return j >= 0 && id == pair_id(j) ? j : -1;
}

#define PILLAR_MEMBERS GC_JOJO_KARS, GC_JOJO_WAMUU, GC_JOJO_ESIDISI
static const int16_t SET_PILLAR[] = {PILLAR_MEMBERS, -1};
/* The Part sets hold every challenger of the Part, the second batch included (lorenzo's file groups them by Part). */
static const int16_t SET_P2[] = {PILLAR_MEMBERS, GC_JOJO_JOSEPH, GC_JOJO_STROHEIM, GC_JOJO_CAESAR, GC_JOJO_LISALISA, GC_JOJO_SANTANA, GC_JOJO_STRAIZO, -1};
static const int16_t SET_P3[] = {GC_JOJO_JOTARO, GC_JOJO_DIO, GC_JOJO_POLNAREFF, GC_JOJO_KAKYOIN, GC_JOJO_AVDOL, GC_JOJO_VANILLAICE, GC_JOJO_HOLHORSE, GC_JOJO_IGGY, GC_JOJO_OINGO, GC_JOJO_PETSHOP, GC_JOJO_MARIAH, GC_JOJO_OLDJOSEPH, -1};
static const int16_t SET_P4[] = {GC_JOJO_KOICHI, GC_JOJO_KIRA, GC_JOJO_JOSUKE, GC_JOJO_ROHAN, GC_JOJO_SHIGECHI, GC_JOJO_OKUYASU, GC_JOJO_AKIRA, -1};
static const int16_t SET_P5[] = {GC_JOJO_DIAVOLO, GC_JOJO_MISTA, GC_JOJO_RISOTTO, GC_JOJO_GIORNO, GC_JOJO_BRUNO, GC_JOJO_ABBACCHIO, GC_JOJO_NARANCIA, GC_JOJO_GHIACCIO, GC_JOJO_PROSCIUTTO, GC_JOJO_TRISH, GC_JOJO_CIOCCOLATA, GC_JOJO_MARIOZUCCHERO, GC_JOJO_FUGO, -1};
static const int16_t SET_P6[] = {GC_JOJO_JOLYNE, GC_JOJO_PUCCI, GC_JOJO_WEATHER, GC_JOJO_HERMES, GC_JOJO_FF, GC_JOJO_NARCISO, GC_JOJO_JOHNGALLI, GC_JOJO_KENZOU, GC_JOJO_SPORTSMAXX, GC_JOJO_WESTWOOD, -1};
static const int16_t SET_P7[] = {GC_JOJO_VALENTINE, GC_JOJO_GYRO, GC_JOJO_JOHNNY, GC_JOJO_SANDMAN, GC_JOJO_DIEGO, GC_JOJO_MOUNTAINTIM, GC_JOJO_BLACKMORE, GC_JOJO_RINGO, GC_JOJO_STEVENLUCY, GC_JOJO_POCOLOCO, GC_JOJO_HOTPANTS, -1};
/* JoJolion: Tooru is a challenger; Jobin and D'Arby are encounters, so they are one extra member each of their Part's set (see set_progress). */
static const int16_t SET_P8[] = {GC_JOJO_TOORU, GC_JOJO_GAPPY, GC_JOJO_TAMAKIDAMO, GC_JOJO_JOSHU, GC_JOJO_NORISUKE, GC_JOJO_YASUHO, GC_JOJO_KEI, -1};
/* Phantom Blood (lorenzo 2026-11-29) */
static const int16_t SET_P1[] = {GC_JOJO_JONATHAN, GC_JOJO_SPEEDWAGON, GC_JOJO_TARKUS, GC_JOJO_ZEPPELI, -1};
/* The JoJoLands (lorenzo 2026-11-30) */
static const int16_t SET_P9[] = {GC_JOJO_JODIO, GC_JOJO_HOWLER, GC_JOJO_DRAGONA, GC_JOJO_PACO, -1};

static jmask set_mask(const int16_t *l)
{
    jmask m = {{0, 0}};
    for (; *l >= 0; l++) m.w[*l >> 6] |= 1ull << (*l & 63);
    return m;
}

/* ---- the list: by Part, a title above each (lorenzo, 2026-11-23) ---- */

/* The challenger an achievement ("Defeat X" or "Flawless X") is about, or -1. */
int gc_achv_character(int id)
{
    if (id < 0 || id >= GC_ACHV_COUNT) return -1;
    const int j = jojo_of_id(id);
    return j >= 0 ? j : flawless_of_id(id);
}

uint64_t gc_achv_members(int id)
{
    return id == 17 ? set_mask(SET_PILLAR).w[0] : 0;   /* the Pillar Men are all below 64 */
}

typedef char gc_section_groups_follow_each_other[GC_SECTION_FOOTBALL - GC_SECTION_RUNS == GC_ACHV_GROUP_FOOTBALL - GC_ACHV_GROUP_RUNS ? 1 : -1];

static const char *const SECTION_NAMES[GC_SECTION_COUNT] = {
    "Part 1: Phantom Blood", "Part 2: Battle Tendency", "Part 3: Stardust Crusaders", "Part 4: Diamond Is Unbreakable", "Part 5: Golden Wind",
    "Part 6: Stone Ocean", "Part 7: Steel Ball Run", "Part 8: JoJolion", "Part 9: The JOJOLands", "Every Part", "Runs", "Collection", "Eggs",
    "Trainers", "Football",
};

static uint16_t g_order[GC_ACHV_COUNT];
static uint8_t g_section[GC_ACHV_COUNT];
static bool g_order_built;

static void put(int *n, bool *placed, int id, int section)
{
    if (id < 0 || id >= GC_ACHV_COUNT || placed[id] || *n >= GC_ACHV_COUNT) return;
    placed[id] = true;
    g_order[*n] = (uint16_t)id;
    g_section[*n] = (uint8_t)section;
    (*n)++;
}

/* Each Part lists its challengers in table order, each with its "Flawless X" right after the "Defeat X", then the ones that are not challengers (D'Arby and
 * Jobin are encounters of their Parts), then its sets. Then the counts and feats of every Part, then the other groups, each in id order. */
static void build_order(void)
{
    /* DIO Over Heaven is listed with Part 3 (the DIO of that Part) but is no member of its set */
    jmask members[GC_SECTION_PART9 + 1] = {set_mask(SET_P1), set_mask(SET_P2), set_mask(SET_P3), set_mask(SET_P4), set_mask(SET_P5), set_mask(SET_P6),
                                           set_mask(SET_P7), set_mask(SET_P8), set_mask(SET_P9)};
    members[GC_SECTION_PART3].w[GC_JOJO_DIO_HEAVEN >> 6] |= 1ull << (GC_JOJO_DIO_HEAVEN & 63);
    static const int16_t extras[GC_SECTION_PART9 + 1][2] = {{-1, -1}, {-1, -1}, {GC_ACHV_DARBY, GC_ACHV_DARBY_REMATCH}, {-1, -1}, {-1, -1}, {-1, -1}, {-1, -1},
                                                            {GC_ACHV_JOBIN, GC_ACHV_JOBIN_PUNISH}, {-1, -1}};
    static const int16_t sets[GC_SECTION_PART9 + 1][2] = {{GC_ACHV_PHANTOM_BLOOD, -1}, {17, 18}, {19, -1}, {20, -1}, {21, -1}, {22, -1}, {23, -1}, {GC_ACHV_JOJOLION, -1}, {GC_ACHV_JOJOLANDS, -1}};
    bool placed[GC_ACHV_COUNT] = {false};
    int n = 0;
    for (int part = GC_SECTION_PART1; part <= GC_SECTION_PART9; part++) {
        for (int j = 0; j < GC_JOJO_COUNT; j++) {
            if (!jm_has(members[part], j)) continue;
            put(&n, placed, gc_achv_jojo_id(j), part);
            put(&n, placed, gc_achv_flawless_id(j), part);
        }
        for (int k = 0; k < 2; k++) put(&n, placed, extras[part][k], part);
        for (int k = 0; k < 2; k++) put(&n, placed, sets[part][k], part);
    }
    /* what is left of the JoJo group: the counts and feats (a challenger no Part names lands here too, and a test asserts there is none) */
    for (int id = 0; id < GC_ACHV_COUNT; id++) {
        if (gc_achv_defs[id].group != GC_ACHV_GROUP_JOJO) continue;
        put(&n, placed, id, GC_SECTION_ALL);
        if (id == 25) put(&n, placed, GC_ACHV_TWENTY_FACES, GC_SECTION_ALL);   /* Twenty Faces sits between Ten Faces and Every Face */
    }
    for (int id = 0; id < GC_ACHV_COUNT; id++)
        put(&n, placed, id, GC_SECTION_RUNS + (gc_achv_defs[id].group - GC_ACHV_GROUP_RUNS));
    g_order_built = n == GC_ACHV_COUNT;
}

int gc_achv_order(int pos)
{
    if (!g_order_built) build_order();
    return g_order_built && pos >= 0 && pos < GC_ACHV_COUNT ? g_order[pos] : -1;
}

int gc_achv_section(int pos)
{
    if (!g_order_built) build_order();
    return g_order_built && pos >= 0 && pos < GC_ACHV_COUNT ? g_section[pos] : -1;
}

const char *gc_achv_section_name(int section) { return section >= 0 && section < GC_SECTION_COUNT ? SECTION_NAMES[section] : NULL; }

/* ---- the trainers: TrainerType values, the groups of pr_enums.h (Gym Leaders 200.., Elite Four 300.., Champions 350..) ---- */
#define GYM_FIRST TRAINER_TYPE_BROCK
#define GYM_LAST TRAINER_TYPE_GRUSHA
#define ELITE_FIRST TRAINER_TYPE_LORELEI
#define ELITE_LAST TRAINER_TYPE_DRAYTON
#define CHAMPION_FIRST TRAINER_TYPE_BLUE
#define CHAMPION_LAST TRAINER_TYPE_KIERAN

/* The regions, in the order of GC_REGION_*: run-core's e4_fixed table (a run's Elite Four and Champion come from one column of it) and the
 * Gym Leaders' enum ranges. Bruno is in two Elite Fours (Kanto and Johto). */
static const gc_region REGIONS[GC_REGION_COUNT] = {
    {"Kanto", TRAINER_TYPE_BROCK, TRAINER_TYPE_GIOVANNI, {TRAINER_TYPE_LORELEI, TRAINER_TYPE_BRUNO, TRAINER_TYPE_AGATHA, TRAINER_TYPE_LANCE}, {TRAINER_TYPE_BLUE}},
    {"Johto", TRAINER_TYPE_FALKNER, TRAINER_TYPE_CLAIR, {TRAINER_TYPE_WILL, TRAINER_TYPE_KOGA, TRAINER_TYPE_BRUNO, TRAINER_TYPE_KAREN}, {TRAINER_TYPE_RED, TRAINER_TYPE_LANCE_CHAMPION}},
    {"Hoenn", TRAINER_TYPE_ROXANNE, TRAINER_TYPE_JUAN, {TRAINER_TYPE_SIDNEY, TRAINER_TYPE_PHOEBE, TRAINER_TYPE_GLACIA, TRAINER_TYPE_DRAKE}, {TRAINER_TYPE_STEVEN, TRAINER_TYPE_WALLACE}},
    {"Sinnoh", TRAINER_TYPE_ROARK, TRAINER_TYPE_VOLKNER, {TRAINER_TYPE_AARON, TRAINER_TYPE_BERTHA, TRAINER_TYPE_FLINT, TRAINER_TYPE_LUCIAN}, {TRAINER_TYPE_CYNTHIA}},
    {"Unova", TRAINER_TYPE_CILAN, TRAINER_TYPE_MARLON, {TRAINER_TYPE_SHAUNTAL, TRAINER_TYPE_MARSHAL, TRAINER_TYPE_GRIMSLEY, TRAINER_TYPE_CAITLIN}, {TRAINER_TYPE_ALDER, TRAINER_TYPE_IRIS}},
    {"Kalos", TRAINER_TYPE_VIOLA, TRAINER_TYPE_WULFRIC, {TRAINER_TYPE_MALVA, TRAINER_TYPE_SIEBOLD, TRAINER_TYPE_WIKSTROM, TRAINER_TYPE_DRASNA}, {TRAINER_TYPE_DIANTHA}},
    {"Alola", 0, 0, {TRAINER_TYPE_HALA, TRAINER_TYPE_MOLAYNE, TRAINER_TYPE_OLIVIA, TRAINER_TYPE_ACEROLA, TRAINER_TYPE_KAHILI}, {TRAINER_TYPE_KUKUI, TRAINER_TYPE_HAU}},
    {"Galar", TRAINER_TYPE_MILO, TRAINER_TYPE_RAIHAN, {TRAINER_TYPE_MARNIE_ELITE, TRAINER_TYPE_BEDE_ELITE, TRAINER_TYPE_NESSA_ELITE, TRAINER_TYPE_BEA_ELITE, TRAINER_TYPE_ALLISTER_ELITE, TRAINER_TYPE_RAIHAN_ELITE}, {TRAINER_TYPE_LEON, TRAINER_TYPE_MUSTARD}},
    {"Paldea", TRAINER_TYPE_KATY, TRAINER_TYPE_GRUSHA, {TRAINER_TYPE_RIKA, TRAINER_TYPE_POPPY, TRAINER_TYPE_LARRY_ELITE, TRAINER_TYPE_HASSEL}, {TRAINER_TYPE_GEETA, TRAINER_TYPE_NEMONA}},
    {"Blueberry", 0, 0, {TRAINER_TYPE_CRISPIN, TRAINER_TYPE_AMARYS, TRAINER_TYPE_LACEY, TRAINER_TYPE_DRAYTON}, {TRAINER_TYPE_KIERAN}},
};

const gc_region *gc_achv_region(int region) { return region >= 0 && region < GC_REGION_COUNT ? &REGIONS[region] : NULL; }

static bool beaten(const gc_system *sys, int trainer) { return gc_system_has_voucher_unlock(sys, trainer); }

/* how many of the trainers first..last (TrainerType) have been beaten, and how many there are */
static uint32_t beaten_in(const gc_system *sys, int first, int last, uint32_t *total)
{
    uint32_t n = 0;
    for (int t = first; t <= last; t++) n += beaten(sys, t);
    if (total) *total = (uint32_t)(last - first + 1);
    return n;
}

/* progress through a region: Gym Leaders, Elite Four and Champions beaten of all of them */
static void region_progress(const gc_system *sys, int region, uint32_t *have, uint32_t *need)
{
    const gc_region *r = &REGIONS[region];
    uint32_t h = 0, n = 0;
    if (r->gym_first) h += beaten_in(sys, r->gym_first, r->gym_last, &n);
    for (int i = 0; r->elite[i]; i++, n++) h += beaten(sys, r->elite[i]);
    /* the Champion is one slot: a run meets one of a region's Champions (a Red/Lance coin), so beating either one counts, as upstream plays it */
    bool champ = false;
    for (int i = 0; r->champion[i]; i++) champ = champ || beaten(sys, r->champion[i]);
    h += champ;
    n++;
    *have = h;
    *need = n;
}

static uint32_t regions_done(const gc_system *sys)
{
    uint32_t done = 0;
    for (int r = 0; r < GC_REGION_COUNT; r++) {
        uint32_t h, n;
        region_progress(sys, r, &h, &n);
        done += h >= n;
    }
    return done;
}

/* D'Arby and Jobin each have two ways to be beaten (his game or a fight); either one counts as beating him for the Part sets (lorenzo 2026-11-23) */
static bool darby_beaten(const gc_achv_progress *a) { return a->darby_wins > 0 || a->darby_rematch_wins > 0; }
static bool jobin_beaten(const gc_achv_progress *a) { return a->jobin_wins > 0 || a->jobin_punish_wins > 0; }

static int popcount64(uint64_t v)
{
    int n = 0;
    for (; v; v &= v - 1) n++;
    return n;
}
static uint32_t jm_count(jmask m) { return (uint32_t)(popcount64(m.w[0]) + popcount64(m.w[1])); }
static jmask jm_and(jmask a, jmask b) { return (jmask){{a.w[0] & b.w[0], a.w[1] & b.w[1]}}; }
/* how many of a set's members are in mask m, and how many members it has */
static uint32_t in_set(jmask m, const int16_t *set) { return jm_count(jm_and(m, set_mask(set))); }
static uint32_t set_size(const int16_t *set) { return jm_count(set_mask(set)); }

void gc_achv_jojo_won(gc_system *sys, int jojo, uint32_t run_tag, bool clean)
{
    if (!sys || jojo < 0 || jojo >= GC_JOJO_COUNT) return;
    gc_achv_progress *a = &sys->achv;
    set_bit(&a->jojo_beaten, &a->jojo_beaten_hi, a->jojo_beaten_x, jojo);
    if (a->jojo_battles < UINT32_MAX) a->jojo_battles++;
    if (clean) {
        if (a->jojo_clean < UINT32_MAX) a->jojo_clean++;
        set_bit(&a->jojo_clean_mask, &a->jojo_clean_mask_hi, a->jojo_clean_mask_x, jojo);
    }
    if (a->run_tag != run_tag || a->run_jojo == 0) {
        a->run_tag = run_tag;
        a->run_jojo = 0;
    }
    if (a->run_jojo < 255) a->run_jojo++;
    if (a->run_jojo > a->best_run_jojo) a->best_run_jojo = a->run_jojo;
}

/* ---- the Pokedex counts ---- */
#define DEX_SHINY 2ull
#define DEX_VARIANT_3 64ull
#define GEN_COUNT 9
static const uint16_t GEN_LAST[GEN_COUNT] = {151, 251, 386, 493, 649, 721, 809, 905, 1025};

/* the species a new profile starts with already in its Pokedex: they are not catches, so "catch N species" does not count them */
static bool starts_caught(int id)
{
    static uint8_t known[1026];
    static bool built;
    if (!built) {
        static gc_system fresh;
        gc_system_init_defaults(&fresh);
        for (int i = 1; i <= 1025; i++) known[i] = fresh.dex[i].caught_attr != 0;
        built = true;
    }
    return id >= 1 && id <= 1025 && known[id];
}

typedef struct {
    uint32_t caught, catchable, caught_catchable, shiny, shiny3, legendary, legendary_total, legendary_catchable, mythical, gens_done;
} dex_counts;

static void count_dex(const gc_system *sys, dex_counts *c)
{
    memset(c, 0, sizeof *c);
    int gen = 0;
    bool whole = true;
    for (int i = 0; i < pr_species_gen_count; i++) {
        const pr_species_gen *g = &pr_species_gens[i];
        if (g->id < 1 || g->id > 1025 || g->id > GC_MAX_SPECIES_ID) continue;
        while (gen < GEN_COUNT && g->id > GEN_LAST[gen]) {
            if (whole) c->gens_done++;
            whole = true;
            gen++;
        }
        const gc_dex_entry *d = &sys->dex[g->id];
        const bool caught = d->caught_attr != 0;
        const bool leg = g->legendary || g->sub_legendary;
        if (caught && !starts_caught(g->id)) c->caught++;
        if (g->catchable) {
            c->catchable++;
            if (caught) c->caught_catchable++;
            if (!caught) whole = false;
            if (leg) {
                c->legendary_total++;
                if (caught) c->legendary_catchable++;
            }
        }
        if (d->caught_attr & DEX_SHINY) c->shiny++;
        if ((d->caught_attr & DEX_SHINY) && (d->caught_attr & DEX_VARIANT_3)) c->shiny3++;
        if (caught && leg) c->legendary++;
        if (caught && g->mythical) c->mythical++;
    }
    if (gen < GEN_COUNT && whole) c->gens_done++;
}

void gc_achv_wave_reached(gc_system *sys, uint32_t wave)
{
    if (sys && wave > sys->achv.best_wave) sys->achv.best_wave = wave;
}

void gc_achv_egg_hatched(gc_system *sys, int tier, bool shiny)
{
    if (!sys) return;
    if (tier == 2) sys->achv.hatch_feats |= GC_HATCH_EPIC;
    if (tier == 3) sys->achv.hatch_feats |= GC_HATCH_LEGENDARY;
    if (shiny) sys->achv.hatch_feats |= GC_HATCH_SHINY;
}

static void add_sat(uint32_t *v, unsigned n) { *v = n > UINT32_MAX - *v ? UINT32_MAX : *v + n; }

void gc_achv_football_won(gc_system *sys, unsigned wins, unsigned titles, unsigned shutouts, unsigned blowouts)
{
    if (!sys) return;
    add_sat(&sys->achv.fb_wins, wins);
    add_sat(&sys->achv.fb_titles, titles);
    add_sat(&sys->achv.fb_shutouts, shutouts);
    add_sat(&sys->achv.fb_blowouts, blowouts);
}

void gc_achv_darby_won(gc_system *sys)
{
    if (sys) add_sat(&sys->achv.darby_wins, 1);
}

void gc_achv_darby_rematch_won(gc_system *sys)
{
    if (sys) add_sat(&sys->achv.darby_rematch_wins, 1);
}

void gc_achv_jobin_won(gc_system *sys)
{
    if (sys) add_sat(&sys->achv.jobin_wins, 1);
}

void gc_achv_jobin_punish_won(gc_system *sys)
{
    if (sys) add_sat(&sys->achv.jobin_punish_wins, 1);
}

void gc_achv_run_won(gc_system *sys, bool bizarre, uint8_t feats)
{
    if (!sys) return;
    if (bizarre && sys->achv.custom_wins < UINT32_MAX) sys->achv.custom_wins++;
    sys->achv.feats |= feats;
}

bool gc_achv_progress_of(const gc_system *sys, int id, uint32_t *have, uint32_t *need)
{
    if (!sys || id < 0 || id >= GC_ACHV_COUNT) return false;
    const gc_achv_progress *a = &sys->achv;
    const jmask jb = beaten_mask(a);
    uint32_t h, n;
    switch (id) {
    case 17: h = in_set(jb, SET_PILLAR); n = 3; break;
    case 18: h = in_set(jb, SET_P2); n = set_size(SET_P2); break;
    case 19: h = in_set(jb, SET_P3) + darby_beaten(a); n = set_size(SET_P3) + 1; break;   /* D'Arby is one more member (the eleventh since Pet Shop) */
    case 20: h = in_set(jb, SET_P4); n = set_size(SET_P4); break;
    case 21: h = in_set(jb, SET_P5); n = set_size(SET_P5); break;
    case 22: h = in_set(jb, SET_P6); n = set_size(SET_P6); break;
    case 23: h = in_set(jb, SET_P7); n = set_size(SET_P7); break;
    case GC_ACHV_PHANTOM_BLOOD: h = in_set(jb, SET_P1); n = set_size(SET_P1); break;
    case GC_ACHV_JOJOLANDS: h = in_set(jb, SET_P9); n = set_size(SET_P9); break;
    case GC_ACHV_JOJOLION: h = in_set(jb, SET_P8) + jobin_beaten(a); n = set_size(SET_P8) + 1; break;   /* Jobin is the second */
    case 24: h = jm_count(jb); n = 5; break;
    case 25: h = jm_count(jb); n = 10; break;
    case GC_ACHV_TWENTY_FACES: h = jm_count(jb); n = 20; break;
    case 26: h = jm_count(jb); n = GC_JOJO_COUNT; break;
    case 27: h = a->best_run_jojo; n = 3; break;
    case 28: h = a->jojo_battles; n = 100; break;
    case 30: h = sys->stats.classic_wins; n = 1; break;
    case 31: h = sys->stats.classic_wins; n = 5; break;
    case 32: h = sys->stats.classic_wins; n = 10; break;
    case 33: h = sys->stats.classic_wins; n = 25; break;
    case 34: h = sys->stats.classic_wins; n = 50; break;
    case 35: h = a->custom_wins; n = 1; break;
    case 36: h = a->custom_wins; n = 10; break;
    case 37: h = a->best_wave; n = 50; break;
    case 38: h = a->best_wave; n = 100; break;
    case 39: h = a->best_wave; n = 150; break;
    case 40: h = a->best_wave; n = 190; break;
    case 60: h = sys->stats.total_hatches; n = 1; break;
    case 61: h = sys->stats.total_hatches; n = 10; break;
    case 62: h = sys->stats.total_hatches; n = 50; break;
    case 63: h = sys->stats.total_hatches; n = 100; break;
    case 64: h = sys->stats.total_hatches; n = 500; break;
    case 68: case 69: case 70: case 71: case 72: {
        static const uint32_t NEED[5] = {1, 8, 25, 50, 0};
        uint32_t total;
        h = beaten_in(sys, GYM_FIRST, GYM_LAST, &total);
        n = id == 72 ? total : NEED[id - 68];
        break;
    }
    case 73: case 74: case 75: case 76: {
        static const uint32_t NEED[4] = {1, 4, 16, 0};
        uint32_t total;
        h = beaten_in(sys, ELITE_FIRST, ELITE_LAST, &total);
        n = id == 76 ? total : NEED[id - 73];
        break;
    }
    case 77: case 78: case 79: {
        static const uint32_t NEED[3] = {1, 5, 0};
        uint32_t total;
        h = beaten_in(sys, CHAMPION_FIRST, CHAMPION_LAST, &total);
        n = id == 79 ? total : NEED[id - 77];
        break;
    }
    case GC_ACHV_GRAND_TOUR: h = regions_done(sys); n = GC_REGION_COUNT; break;
    case GC_ACHV_DARBY: h = a->darby_wins; n = 1; break;
    case GC_ACHV_DARBY_REMATCH: h = a->darby_rematch_wins; n = 1; break;
    case GC_ACHV_JOBIN: h = a->jobin_wins; n = 1; break;
    case GC_ACHV_JOBIN_PUNISH: h = a->jobin_punish_wins; n = 1; break;
    case 91: h = a->fb_wins; n = 1; break;
    case 92: h = a->fb_wins; n = 10; break;
    case 93: h = a->fb_wins; n = 50; break;
    case 94: h = a->fb_wins; n = 200; break;
    case 95: h = a->fb_titles; n = 1; break;
    case 96: h = a->fb_titles; n = 3; break;
    case 97: h = a->fb_titles; n = 10; break;
    case 98: h = a->fb_shutouts; n = 1; break;
    case 99: h = a->fb_blowouts; n = 1; break;
    default:
        if (id >= GC_ACHV_REGION_FIRST && id < GC_ACHV_REGION_FIRST + GC_REGION_COUNT) {
            region_progress(sys, id - GC_ACHV_REGION_FIRST, &h, &n);
            break;
        }
        if (id < 44 || id >= 68) return false; /* 91.. are cases above */
        {
            dex_counts c;
            count_dex(sys, &c);
            switch (id) {
            case 44: h = c.caught; n = 10; break;
            case 45: h = c.caught; n = 50; break;
            case 46: h = c.caught; n = 100; break;
            case 47: h = c.caught; n = 250; break;
            case 48: h = c.caught; n = 500; break;
            case 49: h = c.caught_catchable; n = c.catchable; break;
            case 50: h = c.shiny; n = 1; break;
            case 51: h = c.shiny; n = 5; break;
            case 52: h = c.shiny; n = 25; break;
            case 53: h = c.shiny3; n = 1; break;
            case 54: h = c.legendary; n = 1; break;
            case 55: h = c.legendary; n = 5; break;
            case 56: h = c.legendary_catchable; n = c.legendary_total; break;
            case 57: h = c.mythical; n = 1; break;
            case 58: h = c.gens_done; n = 1; break;
            case 59: h = c.gens_done; n = GEN_COUNT; break;
            default: return false;
            }
        }
        break;
    }
    if (h > n) h = n;
    if (have) *have = h;
    if (need) *need = n;
    return true;
}

static bool met(const gc_system *sys, int id)
{
    const gc_achv_progress *a = &sys->achv;
    const int jojo = jojo_of_id(id);
    if (jojo >= 0) return jm_has(beaten_mask(a), jojo);
    const int flawless = flawless_of_id(id);
    if (flawless >= 0) return jm_has(clean_mask(a), flawless);
    if (id == 29) return a->jojo_clean > 0;
    if (id == 65) return (a->hatch_feats & GC_HATCH_EPIC) != 0;
    if (id == 66) return (a->hatch_feats & GC_HATCH_LEGENDARY) != 0;
    if (id == 67) return (a->hatch_feats & GC_HATCH_SHINY) != 0;
    if (id == 41) return (a->feats & GC_FEAT_SIX_UNEVOLVED) != 0;
    if (id == 42) return (a->feats & GC_FEAT_SOLO) != 0;
    if (id == 43) return (a->feats & GC_FEAT_NO_BALL) != 0;
    uint32_t h, n;
    return gc_achv_progress_of(sys, id, &h, &n) && h >= n;
}

bool gc_achv_unlocked(const gc_system *sys, int id)
{
    return sys && id >= 0 && id < GC_ACHV_COUNT && sys->achievement_flags[gc_achv_slot(id)] != 0;
}

const char *gc_achv_reward_name(const gc_achv_def *d)
{
    static const char *const one[] = {"1 Egg Voucher", "1 Egg Voucher Plus", "1 Egg Voucher Premium", "1 Egg Voucher Golden"};
    static const char *const two[] = {"2 Egg Vouchers", "2 Egg Vouchers Plus", "2 Egg Vouchers Premium", "2 Egg Vouchers Golden"};
    static const char *const eggs[] = {"1 Common Egg", "1 Rare Egg", "1 Epic Egg", "1 Legendary Egg"};
    if (!d) return "";
    switch (d->reward) {
    case GC_AREW_VOUCHER: return d->arg < 4 ? (d->n == 1 ? one[d->arg] : two[d->arg]) : "";
    case GC_AREW_EGG: return d->arg < 4 ? eggs[d->arg] : "";
    case GC_AREW_SHINY_EGG: return "1 Egg with a guaranteed tier 3 shiny";
    }
    return "";
}

/* the reward goes to the profile; false when it cannot be given now (the egg list is full) and nothing changed */
static bool give(gc_system *sys, int id, const char *seed_text, uint64_t now_ms)
{
    const gc_achv_def *d = &gc_achv_defs[id];
    switch (d->reward) {
    case GC_AREW_VOUCHER:
        gc_system_add_voucher_count(sys, d->arg, d->n);
        return true;
    case GC_AREW_EGG:
    case GC_AREW_SHINY_EGG: {
        char seed[25];
        /* 24 characters of the run's text and the achievement, so each reward egg has its own draw */
        snprintf(seed, sizeof seed, "%.20s%03d", seed_text ? seed_text : "achievement", id);
        return gc_system_gift_egg(sys, d->arg, d->reward == GC_AREW_SHINY_EGG, seed, now_ms);
    }
    }
    return false;
}

int gc_achv_evaluate(gc_system *sys, const char *seed_text, uint64_t now_ms, gc_achv_new *out)
{
    if (out) out->n = 0;
    if (!sys) return 0;
    int n = 0;
    for (int id = 0; id < GC_ACHV_COUNT; id++) {
        if (sys->achievement_flags[gc_achv_slot(id)] || !met(sys, id)) continue;
        if (!give(sys, id, seed_text, now_ms)) continue;
        sys->achievement_flags[gc_achv_slot(id)] = 1;
        if (out && out->n < GC_ACHV_MAX_NEW) out->id[out->n++] = (uint16_t)id;
        n++;
    }
    return n;
}

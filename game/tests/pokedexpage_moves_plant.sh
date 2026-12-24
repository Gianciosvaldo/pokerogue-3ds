#!/bin/sh
# The species page's level, egg and TM moves: show pokedexpage_moves_test can fail. Each plant changes one line of a copy of source/pokedexpage_model.c, rebuilds the test
# with it and runs it on the fixture; every copy must exit 1.
# Usage: tests/pokedexpage_moves_plant.sh [fixture [tm-fixture]]   (from any folder; they default to fixtures/pokedex-moves and pokedex-tm.native.txt.gz)
set -e
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
FIX=${1:-$HERE/fixtures/pokedex-moves.native.txt.gz}
TMFIX=${2:-$HERE/fixtures/pokedex-tm.native.txt.gz}
WORK=${WORK:-/tmp/pokedexpage-moves-plant}
fails=0; total=0
rm -rf "$WORK"; mkdir -p "$WORK"
# plant <name> <sed expression>
plant() {
  NAME=$1; EXPR=$2
  cp "$HERE/../source/pokedexpage_model.c" "$WORK/pokedexpage_model.c"
  sed -i "$EXPR" "$WORK/pokedexpage_model.c"
  n=$(diff "$HERE/../source/pokedexpage_model.c" "$WORK/pokedexpage_model.c" | grep -c '^>' || true)
  [ "$n" = 1 ] || { echo "$NAME: the change didn't apply ($n lines)"; exit 2; }
  rm -f "$WORK/t"
  make -s -C "$HERE" PPV_MODEL="$WORK/pokedexpage_model.c" PPV_EXE="$WORK/t" "$WORK/t" >/dev/null 2>&1 || { echo "$NAME: the changed copy doesn't build"; exit 2; }
  st=0; timeout 60 "$WORK/t" "$FIX" >"$WORK/out.txt" 2>&1 || st=$?
  echo "$NAME: exit $st, $(tail -1 "$WORK/out.txt")"
  total=$((total + 1))
  [ "$st" = 1 ] || fails=$((fails + 1))
}
plant level-moves-of-the-unseen  '/^int pdp_level_moves/,/^}/s/if (!seen(s)) return -1;/;/'
plant level-moves-of-form-zero   's/gc_dex_level_moves(s->species, s->form_index, rows/gc_dex_level_moves(s->species, 0, rows/'
plant level-moves-of-the-starter 's/gc_dex_level_moves(s->species, s->form_index, rows/gc_dex_level_moves(s->starter_id, s->form_index, rows/'
plant level-row-level-lost       's/rows\[i\].move, true, rows\[i\].level, (uint8_t)rows\[i\].source};/rows[i].move, true, 1, (uint8_t)rows[i].source};/'
plant level-row-source-lost      's/rows\[i\].move, true, rows\[i\].level, (uint8_t)rows\[i\].source};/rows[i].move, true, rows[i].level, 0};/'
plant level-cancel-missing       '/^int pdp_level_moves/,/^}/s/return got + 1;/return got;/'
plant egg-moves-of-the-unseen    '/^int pdp_egg_moves/,/^}/s/if (!seen(s)) return -1;/;/'
plant egg-moves-of-the-page      's/gc_starter_egg_moves_data\[i\].species == s->starter_id/gc_starter_egg_moves_data[i].species == s->species/'
plant egg-moves-empty-listed     's/if (!e || !e->egg_moves\[0\]) return 0;.*/if (!e) return 0;/'
plant egg-unlocks-of-the-page    's/const unsigned unlocked = s->sys->starters\[s->starter_id\].egg_moves;/const unsigned unlocked = s->sys->starters[s->species].egg_moves;/'
plant egg-unlock-bit-off         's/(unlocked \& (1u << i)) != 0/(unlocked \& (1u << (i + 1))) != 0/'
plant egg-rare-header-late       's/if (i == 3) out\[n++\]/if (i == 2) out[n++]/'
plant egg-common-header-missing  '/^int pdp_egg_moves/,/^}/s/out\[n++\] = (pdp_entry){PDE_COMMON_HEADER, 0, true, 0, 0};/;/'
plant egg-fourth-missing         '/^int pdp_egg_moves/,/^}/s/for (int i = 0; i < 4; i++) {/for (int i = 0; i < 3; i++) {/'
plant note-evolution-is-recall   's/if (e->level == 0) return PDP_NOTE_EVOLUTION;/if (e->level == 0) return PDP_NOTE_RECALL;/'
plant note-recall-is-starter     's/if (e->level == -1) return PDP_NOTE_RECALL;/;/'
plant note-starter-below-five    's/if (e->level <= 5) return PDP_NOTE_STARTER;/if (e->level < 5) return PDP_NOTE_STARTER;/'
plant note-prevo-never           's/return e->source > 1 ? PDP_NOTE_PREVO : PDP_NOTE_LEVEL_UP;/return PDP_NOTE_LEVEL_UP;/'
plant list-stops-on-egg-headers  's/ || e\[i\].kind == PDE_COMMON_HEADER || e\[i\].kind == PDE_RARE_HEADER;/;/'
# the TM moves, against their own fixture
FIX=$TMFIX
plant tm-moves-of-the-unseen     '/^int pdp_tm_moves/,/^}/s/if (!seen(s)) return -1;/;/'
plant tm-moves-of-form-zero      's/tm_list(s->species, s->form_index)/tm_list(s->species, 0)/'
plant tm-moves-of-the-starter    's/tm_list(s->species, s->form_index)/tm_list(s->starter_id, s->form_index)/'
plant tm-none-is-refused         's/if (!l || !l->n) return 0;/if (!l || !l->n) return -1;/'
plant tm-names-backwards         's/strcmp(name(out\[at - 1\].id), own) > 0/strcmp(name(out[at - 1].id), own) < 0/'
plant tm-unsorted                's/strcmp(name(out\[at - 1\].id), own) > 0/strcmp(name(out[at - 1].id), own) > 0 \&\& !at/'
plant tm-cancel-missing          '/^int pdp_tm_moves/,/^}/s/return n;$/return n - 1;/'
plant tm-number-off              's/\*number = k;/*number = k - 1;/'
plant tm-tier-off                's/\*tier = pr_tm_tier\[move\] \& 7;/*tier = (pr_tm_tier[move] \& 7) + 1;/'
printf 'plants: %d run, %d not caught\n' "$total" "$fails"
[ "$fails" = 0 ]

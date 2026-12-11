/* starter_colors: upstream's getStarterColors (src/utils/pokemon-utils.ts) over starter-colors.json, which data.pak carries under that name: for each starter
 * species the tints of its candy, {"<species id>": ["<candy>", "<overlay>"]}, six hex digits each. The candy bar tints its icon with them; a species the file
 * does not list is white and white. (Upstream's fallback is the string "#FFFFFF", which its own hexRegex does not accept, so there it would tint the candy
 * black: that is no one's intent, this draws it white.) The file is read, looked in and let go for each question (about 15 KB and the
 * questions are rare: a candy bar a few times per run), so nothing of it stays in memory. */
#ifndef GM_STARTER_COLORS_H
#define GM_STARTER_COLORS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* The tints of `species_id`'s candy and its overlay, 0xRRGGBB. */
void starter_colors(int species_id, uint32_t* candy, uint32_t* overlay);

/* The lookup alone, over the text of the file: true when the species is listed (with a pair of strings), else the two are left as they were. A string that
 * is not exactly six hex digits is black, as upstream's rgbHexToRgba reads it. */
bool starter_colors_parse(const char* json, size_t len, int species_id, uint32_t* candy, uint32_t* overlay);

#ifdef __cplusplus
}
#endif
#endif

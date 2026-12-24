// "A" or "an" before a word, by its sound (the Pacific playtest, 24 December 2026: "A American corps has taken Marcus
// Island", "A Italian landing"). One helper for every sentence that puts the article before a nation's adjective.

/** The article a word takes: an American, an Italian, an Indian; a British, a Ukrainian, a Uruguayan, a European. */
export function aAn(word: string, capital = false): string {
  const w = word.trim().toLowerCase();
  const an = /^[aio]/.test(w) ? !/^on(e|ce)\b/.test(w) : /^e/.test(w) ? !/^eu/.test(w) : /^u/.test(w) ? !/^(uni|ukr|uru|uga|uzb|us[aeu]|ute|utop)/.test(w) : /^(hono|hones|hour|heir)/.test(w);
  return capital ? (an ? 'An' : 'A') : an ? 'an' : 'a';
}

// "A" or "an" before a word or a figure, by its sound, for every sentence the player reads.
//
// (The campaign playtest of 24 December 2026: the red alarm said "A Italian corps has taken Ioannina.") The sentences that
// put a country's name after "a" were written with "a" and read wrong for Italy, America, Ireland and Iraq. They ask here
// now, and so do the chances in figures ("an 8% chance", "an 80% chance").

/** Whether a word (or a figure) opens with a vowel's sound: Italian, 8%, 11, 80%; not Uruguayan, not 100%. */
const vowel = (word: string): boolean =>
  /^\d/.test(word) ? /^(8|11(?!\d)|18(?!\d))/.test(word) : /^[AEIOU]/i.test(word) && !/^(Uru|Ukr|Uni|Eu|Use|Usu)/i.test(word);

/** 'a' or 'an' before a word: an Italian, a Uruguayan. */
export const aAn = (word: string): string => (vowel(word) ? 'an' : 'a');
/** The same at the head of a sentence. */
export const AAn = (word: string): string => (vowel(word) ? 'An' : 'A');

/**
 * A unit's name as a screen shows it: without the historian's note in brackets behind it. "11th African Division (the 1st
 * African until November 1940)" stood on the map and in the list of a war that never reached that November the way the
 * record did; "Nasi's force (the Eastern sector: five colonial brigades, ...)" filled two lines. Display only: the rules,
 * the order of battle and the saves go by the whole name. The notes are in data/campaign/unitnotes.json.
 */
import data from '../../data/campaign/unitnotes.json';

const NOTES = new RegExp(` \\((?:${data.notes.map((n) => n.replace(/[.*+?^${}()|[\]\\]/g, '\\$&')).join('|')})\\)`, 'g');

/** A name, or a sentence with names in it, without those notes. */
export const nameSaid = (text: string): string => (text.includes(' (') ? text.replace(NOTES, '') : text);

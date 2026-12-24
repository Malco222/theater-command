// The field a fleet-action recording opens with (record.ts): TC.seaStart's field, and what it leaves to the ticket.
// Its own file, with nothing of Node's in it, so the tests can read the recorder's field without running the recorder.
// The shape is the rules' own (src/battle/sea/desk.ts sceneField): a live battle's start hands the same one as 'look'.

export { sceneField as recordField, type FieldLook } from '../../src/battle/sea/desk';

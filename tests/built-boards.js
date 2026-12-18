import {boardProfiles} from '../web/board-profiles.js';

// Boards whose firmware this repository builds. The Waveshare P4 Knob Beta 2
// package is verified against its separate official GitHub release
// (tools/fetch_p4_knob_carryover.py) and is checked by p4-knob-carryover.test.js.
export const carriedBoards=new Set(['waveshare_p4_knob']);
export const builtProfiles=Object.fromEntries(Object.entries(boardProfiles).filter(([board,p])=>!carriedBoards.has(board)&&p.releaseChannel!=='development'&&!p.dedicatedInstaller));

// Development profiles have separate version-specific contract tests.

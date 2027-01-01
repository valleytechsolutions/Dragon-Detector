import {boardProfiles} from '../web/board-profiles.js';

// Boards whose firmware this repository builds. The Waveshare P4 Knob Beta 2
// package is published from its own source and is checked by
// p4-knob-carryover.test.js. Chain Captain, C5 1.69 and ESP-Mosaico packages
// are built from their hardware branches and are checked by
// chain-captain-web.test.js, rectangular-release.test.js and mosaico-web.test.js.
export const carriedBoards=new Set(['waveshare_p4_knob','chain_captain','waveshare_c5_169','esp_mosaico']);
export const builtProfiles=Object.fromEntries(Object.entries(boardProfiles).filter(([board])=>!carriedBoards.has(board)));

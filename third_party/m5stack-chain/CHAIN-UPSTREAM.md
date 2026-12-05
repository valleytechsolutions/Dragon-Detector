# Chain Captain dependencies

These official M5Stack libraries are pinned only for the `chain_captain` environment. Existing board pins remain unchanged.

| Library | Commit | License |
| --- | --- | --- |
| [M5Unified](https://github.com/m5stack/M5Unified) | `fb20bf98cf73416bf15e004cd4b2237972900f7d` | MIT |
| [M5GFX](https://github.com/m5stack/M5GFX) | `504242a08f9f0518455596316cd83e92c66aeb10` | MIT, with embedded component notices retained upstream |
| [M5Chain](https://github.com/m5stack/M5Chain) | `277dcfe84a5712ef1bb07299f923360c5482d107` | MIT |

The Chain library supplies discovery and UART commands for RGB U218 and Buzzer U224. The Dragon Detector adapter supplies output scheduling, detection policy, button navigation and settings integration. The official [Captain UserDemo](https://github.com/m5stack/M5Chain-Captain-UserDemo) and M5Stack schematics informed the power routing and pin assignments.

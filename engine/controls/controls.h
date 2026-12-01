#ifndef CONTROLS_H
#define CONTROLS_H

#include <stdbool.h>

/*
 * Input layer. The game was written against PSP buttons, so the PSP names are
 * kept as the game's logical buttons (60+ call sites use them). They are
 * mapped to SDL2 GameController buttons in controls.c:
 *
 *   PSP_CTRL_CROSS    -> A (south)      PSP_CTRL_UP/DOWN/LEFT/RIGHT -> D-pad
 *   PSP_CTRL_CIRCLE   -> B (east)       PSP_CTRL_LTRIGGER -> L1 (left shoulder)
 *   PSP_CTRL_SQUARE   -> X (west)       PSP_CTRL_RTRIGGER -> R1 (right shoulder)
 *   PSP_CTRL_TRIANGLE -> Y (north)      PSP_CTRL_START / SELECT -> Start / Back
 *   L2/R2 also act as PSP L/R. Left stick -> analog "nub".
 *   NFH_BUTTONS=swapped swaps the face-button layout; see controls.c.
 */
#define PSP_CTRL_SELECT    0x00000001
#define PSP_CTRL_START     0x00000008
#define PSP_CTRL_UP        0x00000010
#define PSP_CTRL_RIGHT     0x00000020
#define PSP_CTRL_DOWN      0x00000040
#define PSP_CTRL_LEFT      0x00000080
#define PSP_CTRL_LTRIGGER  0x00000100
#define PSP_CTRL_RTRIGGER  0x00000200
#define PSP_CTRL_TRIANGLE  0x00001000
#define PSP_CTRL_CIRCLE    0x00002000
#define PSP_CTRL_CROSS     0x00004000
#define PSP_CTRL_SQUARE    0x00008000
#define PSP_CTRL_HOME      0x00010000

void controls_init(void);
void controls_read(void);       /* call once per frame; also pumps SDL events */
bool controls_pressed(const unsigned int button);
bool controls_held(const unsigned int button);
bool controls_released(const unsigned int button);
int  controls_AnalogX(void);    /* -128..127, like the PSP nub (negative = left) */
int  controls_AnalogY(void);    /* -128..127 (negative = up) */

#endif /* CONTROLS_H */

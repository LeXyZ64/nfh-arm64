#include "platform.h"

#include <stdlib.h>
#include <SDL.h>

#include "../graphics/g2d.h"
#include "../fonts/intraFont.h"
#include "../NFHSound/NFHSound.h"

void platform_exit(void) {
    static int exiting = 0;
    if (exiting)
        return;
    exiting = 1;
    NFHSoundShutdown();
    intraFontShutdown();
    g2dTerm();
    SDL_Quit();
    exit(0);
}

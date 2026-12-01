#ifndef PLATFORM_H
#define PLATFORM_H

/* Orderly shutdown (audio, video, SDL) then exit(0).
 * Replaces sceKernelExitGame() and the PSP "HOME button" exit callback. */
void platform_exit(void);

#endif

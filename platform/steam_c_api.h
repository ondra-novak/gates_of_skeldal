#ifndef _STEAM_C_API_SKELDAL
#define _STEAM_C_API_SKELDAL

#include "SDL_stdinc.h"
#include <stdint.h>
#include "achievements.h"

#ifdef __cplusplus
extern "C" {
#endif


void initialize_steam_client();
void shutdown_steam_client();

/* Achievements (set_achievement, clear_achievement, ...) are declared in
 * achievements.h - they are backend neutral (steam | galaxy | none).
 * This header only adds the Steam specific services (client, workshop);
 * in a build without Steam these are no-op stubs. */

/// returns whether steam is available
/**
 * @return
 */
char is_steam_available();



typedef void (*workshop_update_cb)(int result, const char *message, uint64_t upload_bytes, uint64_t total_bytes, void *context);

void steam_upload_to_workshop(const char *file, workshop_update_cb callback, void *context);


#ifdef __cplusplus
}
#endif
#endif

/* FutoXBoard non-commercial Linux port. See original LICENSE.md. */
#ifndef FUTOXBOARD_ENGINE_H
#define FUTOXBOARD_ENGINE_H
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef struct fxb_engine fxb_engine;
enum fxb_status { FXB_OK=0, FXB_INVALID=1, FXB_NOT_FOUND=2, FXB_FAILURE=3 };
/* ABI 1: ephemeral v403 dictionary. Handles and all calls must be serialized
 * on one thread (upstream timekeeping is shared). No persistence, telemetry,
 * input capture or suggestion ranking. Locale is one of en, ru, uk. */
unsigned fxb_abi_version(void);
fxb_engine *fxb_create(const char *locale);
void fxb_destroy(fxb_engine *engine);
/* UTF-8 byte span, 1..48 Unicode scalars, no embedded NUL.
 * probability 0..255. Output is unchanged on non-OK lookup. */
int fxb_add(fxb_engine *engine, const char *word, size_t size, int probability);
int fxb_lookup(fxb_engine *engine, const char *word, size_t size, int *probability);
int fxb_remove(fxb_engine *engine, const char *word, size_t size);
#ifdef __cplusplus
}
#endif
#endif

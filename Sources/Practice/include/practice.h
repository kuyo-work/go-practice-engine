#ifndef GO_PRACTICE_H
#define GO_PRACTICE_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

#define GP_ABI_VERSION 1
/* After this many plies only passes are accepted (up to two extra). */
#define GP_MAX_PLIES 4096
typedef struct gp_engine gp_engine;
enum { GP_PASS = -1, GP_EMPTY = 0, GP_BLACK = 1, GP_WHITE = 2 };
enum { GP_SIMPLE_KO = 0, GP_POSITIONAL_SUPERKO = 1 };
enum { GP_FORBID_SUICIDE = 0, GP_ALLOW_SUICIDE = 1 };
enum { GP_OK = 0, GP_INVALID, GP_TURN, GP_OCCUPIED, GP_SUICIDE, GP_REPEAT,
       GP_FINISHED, GP_LIMIT, GP_NO_UNDO, GP_CANCELLED, GP_INTERNAL };
enum { GP_NODES = 0, GP_TIME, GP_ARENA, GP_SETTLED, GP_CAP_PASS };

typedef struct {
    uint32_t abi_version, level; /* 1..5 */
    uint32_t milliseconds, simulations; /* either zero means fallback */
    uint32_t arena_bytes; /* at most 32 MiB */
    uint64_t seed;
} gp_options;

typedef struct {
    int32_t move; /* valid on GP_OK only */
    uint32_t stop, completed, nodes, arena_used, arena_reserved;
} gp_result;

typedef struct {
    int32_t size, turn, passes, plies;
    double komi;
} gp_state;

/* All buffers belong to caller. Lengths in elements. No retained pointers.
   Points x + size*y, origin bottom left. Serialize per handle except cancel.
   Create returns NULL on failure. Destroy after search and cancel calls finish. */
uint32_t gp_version(void);
gp_engine *gp_create(uint32_t abi_version, int32_t size, int32_t ko, int32_t suicide);
void gp_destroy(gp_engine *e);
int32_t gp_komi(gp_engine *e, double komi);
int32_t gp_get_state(const gp_engine *e, gp_state *out);
int32_t gp_board(const gp_engine *e, uint8_t *cells, uint32_t length);
/* Setup replaces board and clears history. Handicap requires a fresh board,
   places 2..9 black stones and gives White the move. */
int32_t gp_setup(gp_engine *e, const uint8_t *cells, uint32_t length, int32_t turn);
int32_t gp_handicap(gp_engine *e, int32_t count);
int32_t gp_legal(const gp_engine *e, int32_t color, int32_t move);
int32_t gp_play(gp_engine *e, int32_t color, int32_t move);
int32_t gp_undo(gp_engine *e);
/* Raw area, black minus white including komi. Optional ownership map
   (NULL,0 to omit). 0 unknown, 1/2 tentative. No dead stone removal. */
int32_t gp_area(const gp_engine *e, double *margin, uint8_t *owners, uint32_t length);
/* Review hints only. Chains in atari are low-confidence candidates for
   host review. Everything else is unknown. Never used in area scoring. */
enum { GP_UNKNOWN = 0, GP_LOW_CONFIDENCE = 1 };
int32_t gp_dead_candidates(const gp_engine *e, uint8_t *flags, uint32_t length);
int32_t gp_defaults(uint32_t level, gp_options *out);
/* Synchronous, does not play. Supply a unique nonzero request id per handle.
   Expiry returns GP_OK. On cancellation no result is written. */
int32_t gp_search(gp_engine *e, uint64_t request, const gp_options *options, gp_result *out);
/* Only concurrent operation. Returns 1 if the matching active search was
   cancelled, 0 for idle, stale, already cancelled or invalid requests. */
int32_t gp_cancel(gp_engine *e, uint64_t request);
#ifdef __cplusplus
}
#endif
#endif

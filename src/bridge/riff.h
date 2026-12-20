#pragma once
#ifdef RIFF_BUILD
#define RIFF_API __declspec(dllexport)
#else
#define RIFF_API __declspec(dllimport)
#endif

// One session per player. Triples are copied, note indices stay in caller order.
// Use a single thread and destroy the handle exactly once.
#ifdef __cplusplus
extern "C" {
#endif
RIFF_API void *__cdecl rs_create(const int *triples, int count, int difficulty, int assist);
RIFF_API void __cdecl rs_destroy(void *session);
RIFF_API int __cdecl rs_step(void *session, int ms, int keyMask);
RIFF_API int __cdecl rs_score(void *session);
RIFF_API int __cdecl rs_combo(void *session);
RIFF_API int __cdecl rs_state(void *session, int index);
#ifdef __cplusplus
}
#endif

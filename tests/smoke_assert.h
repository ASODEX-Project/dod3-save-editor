/* Included first into every unit of the UI smoke test: ImGui asserts are counted, not fatal. */
#pragma once
void smoke_assert(const char* expr, const char* file, int line);
#define IM_ASSERT(_EXPR) ((_EXPR) ? (void)0 : smoke_assert(#_EXPR, __FILE__, __LINE__))

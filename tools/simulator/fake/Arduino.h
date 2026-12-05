// Minimal Arduino API so the sketch code can be compiled on a PC.
#pragma once

#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

template <class A, class B> inline auto min(A a, B b) -> decltype(a < b ? a : b) { return a < b ? a : b; }
template <class A, class B> inline auto max(A a, B b) -> decltype(a > b ? a : b) { return a > b ? a : b; }

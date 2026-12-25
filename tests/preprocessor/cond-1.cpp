// [cpp.cond]
#define A 3
#if A == 3 && defined(A) && !defined B && defined A
ok1
#endif
#if 0
no
#elif (1 << 4) == 16 && -1 < 0 && -1 > 0u && 0x7fffffffffffffff + 0u > 0
ok2
#else
no
#endif
#if unknown_identifier || true && !false
ok3
#endif
#if 0 && (1 / 0)
no
#else
ok4
#endif
#if (2 > 1 ? 10 : 1/0) == 10 && 'a' == 97 && '\n' == 10 && 0b101 == 5 && 0o17 == 15 && 017 == 15 && 1'000 == 1000
ok5
#endif
#ifdef A
ok6
#elifndef A
no
#endif
#ifndef A
no
#elifdef A
ok7
#endif
#if 0
#if 1
no
#else
no
#endif
#unknown directive in a skipped group
#elif 1
ok8
#endif
#if (-1 >> 1) == -1 && (1 ? -1 : 0u) > 0 && ~0u == 18446744073709551615u && -9223372036854775807 - 1 < 0
ok9
#endif
#if not 0 and (1 bitor 2) == 3 and (6 bitand 3) == 2 and (5 xor 1) == 4 and compl 0 == -1 and 1 not_eq 2
ok10
#endif
__LINE__

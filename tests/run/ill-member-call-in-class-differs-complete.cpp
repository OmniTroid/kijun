// expect: ill-formed (no diagnostic required)
// [class.member.lookup]/6: `S::f(1)` in the member-specification of S is a search from its point,
// which finds only `f(long)` (/3); the search from a complete-class context of S also finds `f(int)`,
// declared later, so the program is ill-formed, no diagnostic required. Clang and GCC accept it (exit
// 1); the reference diagnoses it, the log holding the whole class (MODEL.md 14, [I])
struct S { static int f(long) { return 1; } static inline int x = S::f(1); static int f(int) { return 2; } };
int main() { return S::x; }

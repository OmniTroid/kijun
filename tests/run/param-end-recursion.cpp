// expect: exit 1
// expect param-end exit: exit 2
// [expr.call]/7: a recursive call's parameters, each destroyed when its own call exits under `--param-end exit` (S46:
// 3, 9, 2, 9, 1, then g's 7), at the end of the full-expression containing each call under `itanium` (the inner calls'
// full-expressions are in the bodies of the calls that contain them: 3, 9, 2, 9, 7, 1).
extern "C" int putchar(int);
int s = 0;
void mark(int d) { s = s * 10 + d; putchar(48 + d); }
struct P { int v; ~P() { mark(v); } };
int f(P p) { if (p.v < 3) { int r = f(P{p.v + 1}); mark(9); return r; } return p.v; }
int g(int x) { mark(7); return x; }
int main() { g(f(P{1})); return s == 392971 ? 1 : s == 392917 ? 2 : 0; }

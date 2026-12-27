// expect: exit 61
// [expr.unary.general]/1, [dcl.name]/1, [dcl.ambig.res]/2: the parenthesized tokens after sizeof that are no nofun-type-id
// are an expression: `int(a)` (/2's example), `X(M(1))` and `int(*(&a))` (functional casts; no type-id has a name or a
// literal in it) and `X{M(1)}`; [expr.cast]/2: `(int(a))+1` is an addition (/2's example)
struct M { int v; M(int x) : v(x) {} };
struct X { int a, b; X(M m) : a(m.v), b(0) {} };
int main() {
  signed char a = 3;
  int r = 0;
  if (sizeof(int(a)) == sizeof(int)) r += 1;
  if (sizeof(X(M(1))) == sizeof(X)) r += 4;
  if (sizeof(int(*(&a))) == sizeof(int)) r += 8;
  if ((int(a))+1 == 4) r += 16;
  if (sizeof(X{M(1)}) == sizeof(X)) r += 32;
  return r;
}

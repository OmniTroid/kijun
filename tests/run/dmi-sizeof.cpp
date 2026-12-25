// expect: exit 3
// [dcl.ambig.res]/2: `T{` cannot continue a type-id, so `sizeof(T{})` and `(T{}).m` are
// expressions
struct S { int a = 4; long b; };
int main() {
  int r = 0;
  if (sizeof(S{}) == sizeof(S) && sizeof(S{}.a) == sizeof(int)) r += 1;
  if ((S{}).a == 4) r += 2;
  return r;
}

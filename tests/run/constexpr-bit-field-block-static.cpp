// expect: exit 54
// [basic.start.static]/2, [stmt.dcl]/3: a block variable with static storage duration whose initializer reads a
// bit-field of a constexpr block variable is constant-initialized (folded, MODEL.md 9.2), and so is a static
// constexpr object with bit-fields
struct S { int a; unsigned b : 3; int c : 3; };
int f() {
  constexpr S s{1, 13, 4};
  static int z = s.b;
  static constexpr S t{2, 10, 5};
  static int w = t.c;
  return z * 10 + w + 7;
}
int main() { return f(); }

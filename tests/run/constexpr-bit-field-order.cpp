// expect: exit 5
// [basic.start.static]/2: `z`'s initializer is a constant expression reading a bit-field of a constexpr object, so it
// is constant initialization, before the dynamic initialization of `y` (S49; before, dynamic, and f returned 0)
struct S { int a; unsigned b : 3; };
constexpr S s{1, 13};
int f();
int y = f();
int z = s.b;
int f() { return z; }
int main() { return y; }

// expect: exit 0
// [basic.start.static]/2, [dcl.constexpr]/6: namespace-scope objects of a polymorphic class with constexpr constructors
// are constant-initialized (S56; before, their constant evaluation stopped), so a dynamic initializer before them reads
// their values, and a virtual call on them at run time runs the final overrider their folded records give
int f();
int y = f();
struct A { int v; constexpr A(int x) : v(x) {} constexpr virtual int get() const { return v; } };
struct B : A { constexpr B(int x) : A(x) {} constexpr int get() const override { return v * 2; } };
B b(5);
constexpr B cb(3);
const A* pa = &cb;
int f() { return b.v * 100 + cb.get() * 10 + pa->get(); }
int main() { return y == 566 && b.get() == 10 ? 0 : 1; }

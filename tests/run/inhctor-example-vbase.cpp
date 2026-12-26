// expect: exit 0
// [class.inhctor.init]/1, its second example: A(bar()) in B's constructor selects V(int), inherited by A; the V
// subobject is not initialized as part of B's A subobject, so the invocation of V(int) is omitted, and V is
// initialized by C (or B) as their most derived object, by V(); for a complete A it is V(int)
extern "C" int putchar(int);
struct V { int v; V() : v(1) { } V(int x) : v(x) { } };
struct Q { Q() { putchar('q'); } };
struct A : virtual V, Q { using V::V; A() = delete; };
int bar() { return 42; }
struct B : A { B() : A(bar()) { putchar('b'); } };
struct C : B { };
int main() { C c; B b; A a(bar()); putchar('\n'); return c.v == 1 && b.v == 1 && a.v == 42 ? 0 : 1; }

// expect: exit 0
// [class.inhctor.init]/1, its second example: the V subobject is not initialized as part of B's A subobject, so
// the invocation of the inherited V(int), including the evaluation of its argument bar(), is omitted
int called = 0;
struct V { V() = default; V(int) { } };
struct Q { Q() { } };
struct A : virtual V, Q { using V::V; A() = delete; };
int bar() { called = 1; return 42; }
struct B : A { B() : A(bar()) { } };
struct C : B { };
int main() { C c; return called; }

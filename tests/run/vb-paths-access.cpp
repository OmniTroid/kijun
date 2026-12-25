// expect: exit 4
// [class.paths]/1 (its example): W::f and W's members are reached through the public path of A
class W { public: void f() { } int k = 4; };
class A : public virtual W { };
class B : private virtual W { };
class C : public A, public B { void f() { W::f(); } public: int g() { return k; } };
int main() { C c; return c.g(); }

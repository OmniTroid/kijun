// expect: exit 42
// [class.access.virt]/1, /2: access is checked on the function the call names, by the class of the
// object expression: a private overrider called through a public base function, and a public
// overrider of a private base function called from a member of the base
class B { public: virtual int f() { return 1; } private: virtual int g() { return 10; } public: int h(); };
class D : public B { int f() override { return 2; } public: int g() override { return 20; } };
int B::h() { return g(); }
int main() { D d; B& b = d; return b.f() + d.g() + b.h(); }

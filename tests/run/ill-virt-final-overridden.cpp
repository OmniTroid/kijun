// expect: ill-formed
// [class.virtual]/4: a function marked final is not overridden
struct B { virtual void f() const final; };
struct D : B { void f() const; };
int main() { return 0; }

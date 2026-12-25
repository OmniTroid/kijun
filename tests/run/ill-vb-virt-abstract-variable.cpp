// expect: ill-formed
// [class.abstract]/4, [basic.def]/5: B inherits V's pure virtual function through its virtual base
// class, so B is abstract and no variable has its type.
struct V { virtual int f() = 0; };
struct A : virtual V { int f() override { return 3; } };
struct B : virtual V { };
int main() { B b; return 0; }

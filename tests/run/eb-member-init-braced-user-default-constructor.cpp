// expect: erroneous: read of an uninitialized object [basic.indet]/2
// [class.base.init]/7: the mem-initializer `a{}` aggregate-initializes a, whose member s is copy-initialized from {} by a
// user-provided default constructor, without zero-initialization ([dcl.init.general]/9.1); a.k is zero-initialized.
struct S { int x; S() {} };
struct A { S s; int k; };
struct B { A a; B() : a{} {} };
int main() { B b; return b.a.k + b.a.s.x; }

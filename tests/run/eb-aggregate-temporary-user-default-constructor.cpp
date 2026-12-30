// expect: erroneous: read of an uninitialized object [basic.indet]/2
// A class prvalue's aggregate initialization (a build): A{}.s is copy-initialized from {} by a user-provided default
// constructor, without zero-initialization ([dcl.init.general]/9.1); the read is erroneous.
struct S { int x; S() {} };
struct A { int k; S s; };
int main() { return A{}.k + A{}.s.x; }

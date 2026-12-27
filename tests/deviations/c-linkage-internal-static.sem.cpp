// expect: exit 3
// [dcl.link]/5: a static function in a linkage-specification has internal linkage and so no C language
// linkage; [dcl.link]/7: it is not one entity with a function with C language linkage of its name in
// another namespace
extern "C" { static int f() { return 1; } }
namespace A { extern "C" int f() { return 2; } }
int main() { return f() + A::f(); }

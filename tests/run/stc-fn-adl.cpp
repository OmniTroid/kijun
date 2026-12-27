// expect: exit 4
// [basic.lookup.argdep]: argument-dependent lookup finds a static function of the associated namespace
namespace N { struct S {}; static int f(S) { return 4; } }
int main() { N::S s; return f(s); }

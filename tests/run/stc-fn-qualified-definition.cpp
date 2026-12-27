// expect: exit 1
// [dcl.meaning.general]/3, [dcl.stc]/6: a static function of a namespace defined by a qualified name, with
// static
namespace N { static int f(); }
static int N::f() { return 1; }
int main() { return N::f(); }

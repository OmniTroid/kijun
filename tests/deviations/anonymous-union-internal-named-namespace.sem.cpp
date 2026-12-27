// expect: exit 4
// [class.union.anon]/2, [basic.link]/4: a named namespace declared within an unnamed namespace has
// internal linkage, so its anonymous union need not be static
namespace { namespace M { union { int c; char d; }; } }
int main() { M::c = 4; return ::M::c; }

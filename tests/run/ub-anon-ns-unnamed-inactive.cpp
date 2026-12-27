// expect: undefined
// [basic.life]/8, [class.union.general]/2: a read of a member of an anonymous union variable that is
// not active
namespace { union { int a; float f; }; }
int main() { f = 1.0f; return a; }

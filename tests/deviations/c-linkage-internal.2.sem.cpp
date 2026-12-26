// expect: exit 3
// [basic.link]/4, [dcl.link]/5, /7: the function of the unnamed namespace has no language linkage, so
// it is not N's function with C language linkage: two definitions of two functions
namespace { extern "C" int h() { return 1; } }
namespace N { extern "C" int h() { return 3; } }
int main() { return N::h(); }

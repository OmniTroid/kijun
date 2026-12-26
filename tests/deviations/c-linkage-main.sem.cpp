// expect: ill-formed
// [basic.start.main]/3: a program that declares an entity named main with C language linkage, in any
// namespace, is ill-formed; N has external linkage, so its main has C language linkage ([dcl.link]/5)
namespace N { extern "C" int main(); }
int main() { return 0; }

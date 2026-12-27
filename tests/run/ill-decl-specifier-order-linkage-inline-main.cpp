// expect: ill-formed
// [dcl.inline]/1, [basic.def.odr]/13: an inline function with C language linkage odr-used and never defined
extern "C" inline int f();
int main() { return f(); }

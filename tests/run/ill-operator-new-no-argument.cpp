// expect: ill-formed
// [over.match.viable]/2 (S67): every allocation function has a size parameter without a default argument
// ([basic.stc.dynamic.allocation]/1)
#include <new>
int main() { void* p = operator new(); return p ? 0 : 1; }

// expect: not in the reference yet
// [headers], [cpp.include]/4: <exception> is a header of the library the implementation does not provide
// yet (DESIGN.md, component 12)
#include <exception>
int main() { return 0; }

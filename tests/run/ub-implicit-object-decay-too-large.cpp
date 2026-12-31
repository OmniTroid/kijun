// expect: undefined
// [conv.array]/1, [intro.object]/13 (S73): an array-to-pointer conversion of a glvalue of type int[2] designating the start of
// storage operator new returned for one int: no object of type int[2] fits, so under every set of implicitly created objects the
// result of the glvalue is no object of a type similar to its type
#include <new>
using A = int[2];
int main() { void* p = operator new(sizeof(int)); A* pa = static_cast<A*>(p); int* e = *pa; int r = e == nullptr; operator delete(p); return r; }

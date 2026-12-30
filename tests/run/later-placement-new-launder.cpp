// expect: not in the reference yet
// [ptr.launder]: std::launder of <new>, a function template the implementation's header does not declare (component 12)
#include <new>
struct S { const int v; };
int main() { S s{1}; S* p = new (&s) S{2}; return std::launder(p)->v; }

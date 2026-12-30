// expect: ill-formed
// [expr.new]/11: `new (&s) const S{2}` is a prvalue of type pointer to const S, which no standard conversion converts to S*
// ([conv.qual])
#include <new>
struct S { int v; };
int main() { S s{1}; S* p = new (&s) const S{2}; return p->v; }

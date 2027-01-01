// expect: undefined
// [expr.new]/9, [dcl.init.aggr]/6, [basic.indet]/1, /2 (S83): the later elements of `new S[3]{S{1, 2}}` are copy-initialized from
// {}, aggregate initialization, which leaves their padding bits the indeterminate values of the new storage; an unsigned char
// created over one has an indeterminate value, and its use in `*p + 7` is undefined. Before S83 a stop
#include <new>
struct S { char a; int b; };
int main() {
  S* q = new S[3]{S{1, 2}};
  unsigned char* p = static_cast<unsigned char*>(operator new(1, &q[1].a + 1));
  return *p + 7;
}

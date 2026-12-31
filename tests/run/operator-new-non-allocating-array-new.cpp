// expect: exit 0
// [intro.object]/3, /13, /16, [new.delete.placement]/2, [expr.new] (S75): an array new-expression's array of unsigned char
// provides storage; a call of the non-allocating form in it implicitly creates the objects its first use needs, an int and then
// (in a second array) a class, aligned by the start of the array ([expr.new]'s guarantee for arrays of unsigned char, the
// policy's default new alignment); the arrays stay within their lifetimes and delete[] releases them
#include <new>
struct P { int a; int b; };
int main() {
  unsigned char* b = new unsigned char[sizeof(int)];
  int* p = static_cast<int*>(operator new(sizeof(int), b));
  *p = 3;
  int r = *p;
  delete[] b;
  unsigned char* c = new unsigned char[sizeof(P)];
  P* q = static_cast<P*>(operator new(sizeof(P), c));
  q->a = 1;
  q->b = 2;
  r += q->a + q->b;
  delete[] c;
  return r - 6;
}

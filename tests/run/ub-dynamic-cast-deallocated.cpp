// expect: undefined
// [expr.dynamic.cast]/7 (S75): after the delete-expression the pointer points to no object within its lifetime (its storage
// is deallocated); a dynamic_cast to its own class
struct B { virtual ~B() {} int v = 1; };
int main() {
  B* p = new B;
  delete p;
  B* q = dynamic_cast<B*>(p);
  return q ? 0 : 1;
}

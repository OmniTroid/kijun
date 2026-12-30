// expect: exit 9
// [expr.new]/24, /25, [expr.delete]/5 (S63): the default constructor of the allocated type runs after the allocation, its
// member's constructor first; a delete-expression runs the destructor, then the member's ([class.dtor]/13), then
// deallocates; a default-initialized int assigned before it is read
#include <new>
extern "C" int putchar(int);
struct M { M() { putchar('m'); } ~M() { putchar('M'); } };
struct S { int v; M m; S() : v(7) { putchar('s'); } ~S() { putchar('S'); } };
int main() {
  S* s = new S; int v = s->v; delete s; ::delete new S;
  int* i = new int; *i = 2; v += *i; delete i;
  return v;
}

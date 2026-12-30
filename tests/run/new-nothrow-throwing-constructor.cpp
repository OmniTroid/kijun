// expect: exit 3
// [expr.new]/27, /29, /30 (S65): the constructor a nothrow form's object is initialized by throws: the matching placement
// deallocation function operator delete(void*, const std::nothrow_t&) is called ([new.delete.single]/19), the exception goes
// on to the handler; for the array form the completed elements are destroyed first in reverse order ([except.ctor]/3) and
// operator delete[](void*, const std::nothrow_t&) called ([new.delete.array]/17). Output `chcccddh`.
extern "C" int putchar(int);
#include <new>
int k = 0;
struct S { S() { putchar('c'); throw 1; } ~S() { putchar('d'); } };
struct U { U() { putchar('c'); if (++k == 3) throw 2; } ~U() { putchar('d'); } };
int main() {
  int r = 0;
  try { S* p = new (std::nothrow) S; r = p != nullptr; } catch (int) { putchar('h'); r += 1; }
  try { U* q = new (std::nothrow) U[3]; r = q != nullptr; } catch (int) { putchar('h'); r += 2; }
  return r;
}

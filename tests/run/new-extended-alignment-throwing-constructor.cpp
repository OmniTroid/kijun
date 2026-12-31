// expect: exit 0
// [expr.new]/27, /29 (S78): a constructor of a type with new-extended alignment that throws: the normal deallocation function
// lookup ([expr.delete]/9) prefers a function with a std::align_val_t parameter, passed the type's alignment (/10), whose
// precondition holds for the storage operator new(std::size_t, std::align_val_t) returned; the handler is reached. Also the
// nothrow form's matching placement deallocation function (/30), and an array's
#include <new>
struct alignas(32) S { int v; S() { throw 7; } };
struct alignas(64) T { int v; T() { throw 8; } ~T() {} };
int main() {
  int r = 0;
  try { new S; } catch (int x) { r += x; }
  try { new (std::nothrow) S; } catch (int x) { r += x; }
  try { new T[2]; } catch (int x) { r += x; }
  return r - 22;
}

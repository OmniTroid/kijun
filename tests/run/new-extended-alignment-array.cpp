// expect: exit 0
// [expr.new]/20, [expr.delete]/9 (S78): new[] and delete[] of elements with new-extended alignment, with and without <new>'s
// declarations: operator new[](std::size_t, std::align_val_t); operator delete[](void*, std::size_t, std::align_val_t) for a
// class with a non-trivial destructor (the array cookie of max(sizeof(std::size_t), alignof(T)) bytes before the elements,
// DESIGN.md component 1), otherwise the policy's operator delete[](void*, std::align_val_t), as Clang and GCC call them
int n = 0;
struct alignas(64) S { int v = 2; ~S() { n++; } };
struct alignas(64) U { int v = 1; };
int main() {
  S* a = new S[3]; int r = a[2].v; delete[] a;
  U* b = new U[2]; r += b[1].v; delete[] b;
  return r + n - 6;
}

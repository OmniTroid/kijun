// expect: exit 11
// [expr.new]/20, [new.delete.single]/1 (S65): a new-placement of type std::align_val_t selects operator new(std::size_t,
// std::align_val_t), and with std::nothrow operator new(std::size_t, std::align_val_t, const std::nothrow_t&)
// ([new.delete.single]/5); their storage, which no delete-expression of the subset may release ([new.delete.single]/11), is
// never deallocated
#include <new>
int main() {
  int* p = new (std::align_val_t(16)) int(5);
  int* q = new (std::align_val_t{32}, std::nothrow) int(6);
  int* a = new (std::align_val_t(64)) int[2]{0, 0};
  return *p + *q + a[1];
}

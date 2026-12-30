// expect: undefined
// [expr.add]/6 (S70; before, not checked: the element was read through the corresponding type): p points to an element of an
// array of int, and its type is pointer to unsigned int, which is not similar to the element type; the read *p is defined
// ([basic.lval]/11), the addition is not ([expr.add]/6's example, with static_cast through void* for reinterpret_cast)
int main() {
  int arr[5] = {1, 2, 3, 4, 5};
  unsigned int* p = static_cast<unsigned int*>(static_cast<void*>(arr + 1));
  unsigned int k = *p;
  unsigned int* q = p + 1;
  return k == 2u && q != p ? 0 : 1;
}

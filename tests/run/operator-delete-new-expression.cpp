// expect: exit 0
// [new.delete.single]/10, /11 (S67): the storage a new-expression obtained from operator new(std::size_t) (the allocation never
// omitted, DESIGN.md component 1) released by operator delete, unsized or with the size of the object; the object's lifetime
// ends with it ([basic.life]/1)
int main() {
  int* p = new int(1);
  operator delete(p);
  int* q = new int(2);
  operator delete(q, sizeof(int));
  return 0;
}

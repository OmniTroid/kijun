// expect: undefined
// [new.delete.array]/9, [structure.specifications]/3.4 (S64): the storage was deallocated by an intervening array delete
// expression
int main() { int* p = new int[2]; delete[] p; delete[] p; return 0; }

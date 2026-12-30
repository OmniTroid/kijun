// expect: undefined
// [new.delete.single]/10 (S67): operator delete for the storage an array new-expression obtained from operator new[]
int main() { int* q = new int[2]; operator delete(q); return 0; }

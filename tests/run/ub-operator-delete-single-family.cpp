// expect: undefined
// [new.delete.single]/10 (S67): operator delete for a block of memory operator new[] allocated
int main() { void* p = operator new[](4); operator delete(p); return 0; }

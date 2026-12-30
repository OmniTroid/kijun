// expect: undefined
// [new.delete.array]/9 (S67): operator delete[] for a block of memory operator new, not operator new[], allocated
int main() { void* p = operator new(4); operator delete[](p); return 0; }

// expect: undefined
// [new.delete.single]/11 (S67): the size argument is not the size argument passed to the allocation function
int main() { void* p = operator new(4); operator delete(p, 8); return 0; }

// expect: undefined
// [new.delete.single]/10, [structure.specifications]/3.4 (S67): the pointer value an intervening call of operator delete
// invalidated
int main() { void* p = operator new(4); operator delete(p); operator delete(p); return 0; }

// expect: undefined
// [new.delete.single]/10, [structure.specifications]/3.4 (S63): the storage was deallocated by an intervening call
int main() { int* p = new int; delete p; delete p; return 0; }

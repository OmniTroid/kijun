// expect: undefined
// [new.delete.single]/10 (S67): a pointer to an object with automatic storage duration, no block an allocation function allocated
int main() { int x = 1; operator delete(&x); return x; }

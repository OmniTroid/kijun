// expect: undefined
// [new.delete.single]/11 (S67): the size argument for storage a new-expression obtained is the size of its object
int main() { int* p = new int(1); operator delete(p, 2 * sizeof(int)); return 0; }

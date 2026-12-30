// expect: undefined
// [new.delete.array]/10 (S67): the size argument of operator delete[] is not operator new[]'s
int main() { void* p = operator new[](12); operator delete[](p, 8); return 0; }

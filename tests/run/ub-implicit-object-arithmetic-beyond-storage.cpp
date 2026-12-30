// expect: undefined
// [expr.add]/4, [intro.object]/13 (S68): q + 3 for a pointer to int into storage operator new returned for two ints: no array of
// int with more than two elements fits in the storage, so under every choice of implicitly created objects the result points
// outside any array
int main() { int* q = static_cast<int*>(operator new(8)); int* e = q + 3; operator delete(q); return e ? 0 : 1; }

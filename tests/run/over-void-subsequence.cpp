// expect: exit 1
// [over.ics.rank]/3.2.1, [conv.ptr]/2: int* to void* is a proper subsequence of int* to void* then
// to const void* ([over.ics.scs]/2, canonical order)
int f(void*) { return 1; }
int f(const void*) { return 2; }
int main() { int i = 0; return f(&i); }

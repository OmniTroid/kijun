// expect: ill-formed
// [conv.ptr]/1, [over.ics.rank]/4: the null pointer conversions to int* and to long* are not told apart
int f(int*) { return 1; }
int f(long*) { return 2; }
int main() { return f(0); }

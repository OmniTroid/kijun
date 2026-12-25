// expect: ill-formed
// [over.match.best.general]/3 (example): &i to int* beats &i to const int*, but s to short beats s to
// int, so neither function is better than the other and the call is ambiguous
void Fcn(const int*, short) {}
void Fcn(int*, int) {}
int i;
short s = 0;
int main() { Fcn(&i, s); return 0; }

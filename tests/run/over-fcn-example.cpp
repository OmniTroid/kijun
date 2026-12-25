// expect: exit 22
// [over.match.best.general]/3 (example): &i to int* beats &i to const int*, while 1L to short and to
// int are indistinguishable, and 'c' to int (a promotion) beats 'c' to short
int Fcn(const int*, short) { return 1; }
int Fcn(int*, int) { return 11; }
int i;
int main() { return Fcn(&i, 1L) + Fcn(&i, 'c'); }

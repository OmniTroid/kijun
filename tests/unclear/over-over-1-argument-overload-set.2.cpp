// [over.over]/1, [over.best.ics.general]/1 (S92): a candidate whose parameter type selects no function of the overload set is
// not viable, so the other is called.
// clang++ -std=c++2c -pedantic-errors over-over-1-argument-overload-set.2.cpp && ./a.out; echo $?; g++ the same. kijun: exit 10.
int f(int) { return 1; }
long f(long) { return 2; }
int use(int (*)(int)) { return 10; }
int use(char (*)(char)) { return 20; }
int main() { return use(f); }

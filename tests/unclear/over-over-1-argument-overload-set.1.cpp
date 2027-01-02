// [over.over]/1, [over.best.ics.general]/1 (S92): an argument designating an overload set, for two candidates each of whose
// parameter types selects a function of the set: each implicit conversion sequence is an identity (Exact Match), so neither
// candidate is better, ambiguous.
// clang++ -std=c++2c -pedantic-errors over-over-1-argument-overload-set.1.cpp; g++ the same. kijun: ill-formed (ambiguous).
int f(int) { return 1; }
long f(long) { return 2; }
int use(int (*)(int)) { return 10; }
int use(long (*)(long)) { return 20; }
int main() { return use(f); }

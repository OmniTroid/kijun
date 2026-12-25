// expect: ill-formed
// [over.ics.rank]/3.2.5: const int* and const int* const& yield the same type, const int*, so the
// rule does not apply and the sequences are indistinguishable (the example uses volatile, which the
// subset does not have)
int f(const int*) { return 1; }
int f(const int* const&) { return 2; }
int main() { int* p = nullptr; return f(p); }

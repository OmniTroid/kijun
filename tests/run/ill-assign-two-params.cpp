// expect: ill-formed
// [over.assign]/1: an assignment operator has exactly one non-object parameter
struct S { int i; S& operator=(const S&, int); }; int main() { S a{1}; return a.i; }

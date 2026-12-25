// expect: ill-formed
// [conv]: no implicit conversion to an enumeration
enum E { A };
int main() { E e = 1.0; return e; }

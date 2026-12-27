// expect: ill-formed
// [basic.start.main]/3: a program that declares main inline is ill-formed
inline int main() { return 0; }

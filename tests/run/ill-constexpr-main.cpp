// expect: ill-formed
// [basic.start.main]/3: a program that declares main constexpr is ill-formed
constexpr int main() { return 0; }

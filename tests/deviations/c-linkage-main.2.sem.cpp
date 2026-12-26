// expect: ill-formed
// [basic.start.main]/3: the main function shall not be declared with a linkage-specification other
// than "C++"; an entity named main with C language linkage makes the program ill-formed
extern "C" int main() { return 0; }

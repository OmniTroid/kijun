// expect: ill-formed
// [basic.start.main]/1, /3: main in an inline namespace belongs to that namespace, not to the global
// scope: the program defines no main function
inline namespace V { int main() { return 0; } }

// expect: ill-formed
// [basic.start.main]/1, /3: main in an unnamed namespace does not belong to the global scope, so it is
// not the main function, and the program defines none
namespace { int main() { return 0; } }

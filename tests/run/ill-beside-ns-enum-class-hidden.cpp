// expect: ill-formed
// [basic.link]/8, /11: an enumeration hidden by a variable, then a class of its name
enum x { a };
int x;
struct x;
int main() { return 0; }

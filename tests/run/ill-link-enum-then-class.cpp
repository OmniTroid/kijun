// expect: ill-formed
// [basic.link]/8, /11: an enumeration and a class of one name in one scope declare one entity,
// a type of two kinds
enum class E { a };
struct E { int x; };
int main() { return 0; }

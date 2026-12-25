// expect: ill-formed
// [basic.link]/8, /11: a class and an enumeration of one name in one scope declare one entity,
// a type of two kinds
struct S;
enum S { a };
int main() { return 0; }

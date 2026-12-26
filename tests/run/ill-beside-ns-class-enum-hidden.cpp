// expect: ill-formed
// [basic.link]/8, /11: a class and an enumeration of one name in one scope, the class hidden by a variable
// between them: the same entity, declared as types of different kinds
struct x;
int x;
enum x { a };
int main() { return 0; }

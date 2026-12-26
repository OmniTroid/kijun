// expect: ill-formed
// [expr.typeid]/8: no standard library declaration of std::type_info precedes the typeid expression
int main() { typeid(int); return 0; }

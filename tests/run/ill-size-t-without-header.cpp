// expect: ill-formed
// [basic.stc.dynamic.general]/2: the implicit declarations introduce only the names operator new and the others, not std
// or std::size_t, so naming std::size_t without a declaration of it is ill-formed (its note)
int main() { std::size_t n = 4; return (int)n; }

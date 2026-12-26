// expect: ill-formed
// [basic.lookup.elab]/2, /3 (example: `struct Base::Datum;` and `struct Base::Data* pBase;`): a qualified
// name the lookup finds nothing for
struct Base { struct Data; };
struct Base::Datum* pBase;
int main() { return 0; }

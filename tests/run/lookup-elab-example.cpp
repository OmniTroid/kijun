// expect: exit 6
// [basic.lookup.elab]/3, the example's `Base` made a program (friends and `struct Data* Data` declaring a
// class are outside the subset): `struct Data;` in Base declares a nested class, `struct ::Data*` refers to
// the global one and `struct Base::Data*` to the nested one, which is then defined
struct Data { int g = 1; };
struct Base {
  struct Data;
  struct ::Data* thatData;
  struct Base::Data* thisData;
  struct Data { int n = 5; };
};
struct Data;
struct Base::Data* pBase;
int main() {
  Data d;
  Base::Data e;
  Base b{&d, &e};
  pBase = b.thisData;
  return b.thatData->g + pBase->n;
}

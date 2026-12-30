// expect: exit 0
// [basic.lval]/11, [basic.fundamental]/3, /6, /7, /9 (S70): an object of a narrow character type read and written through char and
// unsigned char: one byte, its object representation its value representation, so the value is that of the glvalue's type with the
// same bit pattern; char's signedness, the policy's, is not observed (compared with values converted to char)
int main() {
  unsigned char u = 200;
  char* pu = static_cast<char*>(static_cast<void*>(&u));
  bool r1 = *pu == static_cast<char>(200);
  *pu = static_cast<char>(201);
  bool r2 = u == 201;
  char c = static_cast<char>(-56);
  unsigned char* pc = static_cast<unsigned char*>(static_cast<void*>(&c));
  bool r3 = *pc == 200;
  *pc = 255;
  bool r4 = c == static_cast<char>(255);
  signed char s = -1;
  bool r5 = *static_cast<unsigned char*>(static_cast<void*>(&s)) == 255;
  bool r6 = *static_cast<char*>(static_cast<void*>(&s)) == static_cast<char>(-1);
  char8_t e = u8'a';
  bool r7 = *static_cast<unsigned char*>(static_cast<void*>(&e)) == 97;
  *static_cast<unsigned char*>(static_cast<void*>(&e)) = 98;
  bool r8 = e == u8'b';
  return r1 && r2 && r3 && r4 && r5 && r6 && r7 && r8 ? 0 : 1;
}

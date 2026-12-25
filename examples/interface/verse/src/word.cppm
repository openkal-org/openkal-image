export module verse:word;

import std;

export namespace verse {

struct word {
    std::string letters;
    int at = 0;
};
std::string upper(const word& w);

}  // namespace verse

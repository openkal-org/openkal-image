export module verse.metre;

import std;
import verse;

export namespace verse::metre {

struct foot {
    std::int64_t stressed = 0, light = 0;
    std::int64_t length() const { return stressed + light; }
};

std::vector<foot> scan(const line& l);

class reader {
public:
    virtual ~reader();
    virtual std::string name() const = 0;
    virtual foot next(const word& w) = 0;
    static std::unique_ptr<reader> named(const std::string& name);       // throws std::invalid_argument
};

}  // namespace verse::metre

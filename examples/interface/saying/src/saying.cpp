module saying;
import std;

namespace saying {

std::string joined(const std::vector<std::string>& words) {
    std::string out;
    for (const auto& w : words) out += (out.empty() ? "" : " ") + w;
    return out;
}

void refuse(const std::string& why) { throw std::invalid_argument(why); }

}  // namespace saying

export module saying;
import std;

export namespace saying {

std::string joined(const std::vector<std::string>& words);
void refuse(const std::string& why);          // throws

}  // namespace saying

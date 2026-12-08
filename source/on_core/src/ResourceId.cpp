#include "on/core/ResourceId.hpp"
#include <random>
#include <stdexcept>
namespace on::core {
namespace {
constexpr char kHex[]="0123456789abcdef";
[[nodiscard]] int hexValue(char c) noexcept {
    if(c>='0'&&c<='9') return c-'0';
    if(c>='a'&&c<='f') return c-'a'+10;
    if(c>='A'&&c<='F') return c-'A'+10;
    return -1;
}
}
ResourceId ResourceId::random() {
    static thread_local std::mt19937_64 generator{std::random_device{}()};
    Bytes bytes{};
    for(std::size_t offset=0;offset<bytes.size();offset+=sizeof(std::uint64_t)) {
        const auto value=generator();
        for(std::size_t i=0;i<sizeof(std::uint64_t);++i)
            bytes[offset+i]=static_cast<std::uint8_t>(value>>((7U-i)*8U));
    }
    bytes[6]=static_cast<std::uint8_t>((bytes[6]&0x0FU)|0x40U);
    bytes[8]=static_cast<std::uint8_t>((bytes[8]&0x3FU)|0x80U);
    return ResourceId{bytes};
}
bool ResourceId::tryParse(std::string_view text,ResourceId& output) noexcept {
    if(text.size()!=36||text[8]!='-'||text[13]!='-'||text[18]!='-'||text[23]!='-') return false;
    Bytes parsed{}; std::size_t byteIndex=0; int high=-1;
    for(char c:text) {
        if(c=='-') continue;
        const int value=hexValue(c); if(value<0) return false;
        if(high<0) high=value;
        else { parsed[byteIndex++]=static_cast<std::uint8_t>((high<<4)|value); high=-1; }
    }
    if(byteIndex!=parsed.size()||high>=0) return false;
    output=ResourceId{parsed}; return true;
}
ResourceId ResourceId::parse(std::string_view text) {
    ResourceId result;
    if(!tryParse(text,result)) throw std::invalid_argument("Invalid ResourceId; expected canonical UUID text");
    return result;
}
std::string ResourceId::toString() const {
    std::string result; result.reserve(36);
    for(std::size_t i=0;i<bytes_.size();++i) {
        if(i==4||i==6||i==8||i==10) result.push_back('-');
        result.push_back(kHex[bytes_[i]>>4U]); result.push_back(kHex[bytes_[i]&0x0FU]);
    }
    return result;
}
} // namespace on::core
std::size_t std::hash<on::core::ResourceId>::operator()(const on::core::ResourceId& id) const noexcept {
    std::size_t hash=sizeof(std::size_t)==8?static_cast<std::size_t>(14695981039346656037ULL):static_cast<std::size_t>(2166136261U);
    const std::size_t prime=sizeof(std::size_t)==8?static_cast<std::size_t>(1099511628211ULL):static_cast<std::size_t>(16777619U);
    for(const auto byte:id.bytes()) { hash^=static_cast<std::size_t>(byte); hash*=prime; }
    return hash;
}

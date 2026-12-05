#include "uvw/import/MhwWeightsImporter.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <limits>
#include <string>
#include <unordered_set>
#include <utility>
#include <vector>
namespace uvw::import {
namespace {
struct Entry { std::uint32_t vertex; float weight; };
struct Group { std::string name; std::vector<Entry> entries; };
class Parser {
public:
 explicit Parser(std::string_view s):src(s){}
 bool parse(std::vector<Group>& out,std::string& err) {
  ws(); if(!take('{')) return bad(err,"MHW root must be an object.");
  bool found=false; ws(); if(take('}')) return bad(err,"MHW weights object is missing.");
  for(;;) {
   std::string key; if(!str(key)||!take(':')) return bad(err,"Malformed MHW root object.");
   if(key=="weights") { if(found) return bad(err,"Duplicate MHW weights key."); found=true; if(!weights(out,err)) return false; }
   else if(!skip(0)) return bad(err,"Malformed MHW metadata.");
   ws(); if(take('}')) break; if(!take(',')) return bad(err,"Malformed MHW root separator.");
  }
  ws(); if(pos!=src.size()) return bad(err,"Trailing data after MHW JSON.");
  if(!found) return bad(err,"MHW weights object is missing."); return true;
 }
private:
 bool bad(std::string& e,std::string s){e=std::move(s);return false;}
 void ws(){while(pos<src.size()&&(src[pos]==' '||src[pos]=='\t'||src[pos]=='\r'||src[pos]=='\n'))++pos;}
 bool take(char c){ws();if(pos>=src.size()||src[pos]!=c)return false;++pos;return true;}
 bool str(std::string& out){
  ws();if(pos>=src.size()||src[pos++]!='"')return false;out.clear();
  while(pos<src.size()){char c=src[pos++];if(c=='"')return true;if(static_cast<unsigned char>(c)<0x20)return false;
   if(c!='\\'){out.push_back(c);continue;}if(pos>=src.size())return false;char e=src[pos++];
   switch(e){case '"':case '\\':case '/':out.push_back(e);break;case 'b':out.push_back('\b');break;case 'f':out.push_back('\f');break;case 'n':out.push_back('\n');break;case 'r':out.push_back('\r');break;case 't':out.push_back('\t');break;
    case 'u':{if(pos+4>src.size())return false;unsigned v=0;for(int i=0;i<4;++i){char h=src[pos++];v<<=4;if(h>='0'&&h<='9')v|=unsigned(h-'0');else if(h>='a'&&h<='f')v|=unsigned(h-'a'+10);else if(h>='A'&&h<='F')v|=unsigned(h-'A'+10);else return false;}if(v>0x7f)return false;out.push_back(char(v));break;}
    default:return false;}
  }return false;
 }
 bool number(double& v){ws();size_t b=pos;while(pos<src.size()){char c=src[pos];if((c>='0'&&c<='9')||c=='-'||c=='+'||c=='.'||c=='e'||c=='E')++pos;else break;}if(b==pos)return false;std::string t(src.substr(b,pos-b));char* end=nullptr;v=std::strtod(t.c_str(),&end);return end==t.c_str()+t.size()&&std::isfinite(v);}
 bool weights(std::vector<Group>& out,std::string& err){
  if(!take('{'))return bad(err,"MHW weights must be an object.");if(take('}'))return true;
  for(;;){Group g;if(!str(g.name)||!take(':')||!take('['))return bad(err,"Malformed MHW group.");
   if(!take(']'))for(;;){if(!take('['))return bad(err,"MHW entry must be [vertex, weight].");double vi=0,w=0;
    if(!number(vi)||!take(',')||!number(w)||!take(']'))return bad(err,"Malformed MHW vertex-weight pair.");
    if(vi<0||vi>std::numeric_limits<std::uint32_t>::max()||std::floor(vi)!=vi||w<0||w>1)return bad(err,"MHW vertex or weight is out of range.");
    g.entries.push_back({static_cast<std::uint32_t>(vi),static_cast<float>(w)});
    if(take(']'))break;if(!take(','))return bad(err,"Malformed MHW entries separator.");
   }
   out.push_back(std::move(g));if(take('}'))return true;if(!take(','))return bad(err,"Malformed MHW group separator.");
  }
 }
 bool skip(unsigned depth){
  if(depth>64)return false;ws();if(pos>=src.size())return false;
  if(src[pos]=='"'){std::string x;return str(x);}
  if(src[pos]=='{'){++pos;if(take('}'))return true;for(;;){std::string k;if(!str(k)||!take(':')||!skip(depth+1))return false;if(take('}'))return true;if(!take(','))return false;}}
  if(src[pos]=='['){++pos;if(take(']'))return true;for(;;){if(!skip(depth+1))return false;if(take(']'))return true;if(!take(','))return false;}}
  for(std::string_view lit:{"true","false","null"})if(src.substr(pos,lit.size())==lit){pos+=lit.size();return true;}
  double x=0;return number(x);
 }
 std::string_view src;size_t pos=0;
};
uvw::avatar::JointIndex resolve(std::string_view name,const uvw::avatar::SkeletonDefinition& skeleton,const uvw::avatar::CanonicalRigBinding& rig){
 auto j=skeleton.findJoint(name);if(j!=uvw::avatar::kInvalidJointIndex)return j;
 if(name.starts_with("DEF-"))j=skeleton.findJoint(name.substr(4));else{std::string def="DEF-";def.append(name);j=skeleton.findJoint(def);}
 if(j!=uvw::avatar::kInvalidJointIndex)return j;
 if(const auto* bone=uvw::avatar::CanonicalBoneRegistry::findByName(name))return rig.findJoint(bone->id);
 return uvw::avatar::kInvalidJointIndex;
}
}
bool MhwWeightsImporter::applyOverrides(std::string_view json,std::size_t count,const uvw::avatar::SkeletonDefinition& skeleton,const uvw::avatar::CanonicalRigBinding& rig,uvw::asset::SkinningData& skin,MhwImportStats* statsOut,std::string* errorOut){
 auto fail=[&](std::string m){if(errorOut)*errorOut=std::move(m);return false;};
 if(count==0||skin.vertexCount()!=count||skin.vertexInfluenceOffsets.size()!=count+1)return fail("MHW target SkinningData does not match clothing vertex count.");
 std::vector<Group> groups;std::string parseError;Parser parser(json);if(!parser.parse(groups,parseError))return fail(std::move(parseError));
 std::vector<std::vector<uvw::asset::SkinInfluence>> vertices(count);
 for(size_t v=0;v<count;++v){auto span=skin.vertexInfluences(v);if(span.empty())return fail("MHW base SkinningData has an invalid vertex influence range.");vertices[v].assign(span.begin(),span.end());}
 MhwImportStats stats;std::unordered_set<uvw::avatar::JointIndex> replaced;
 for(const auto& group:groups){
  if(group.name.starts_with("mhmask-")||group.entries.empty()){++stats.ignoredGroups;continue;}
  auto joint=resolve(group.name,skeleton,rig);if(joint==uvw::avatar::kInvalidJointIndex){++stats.ignoredGroups;continue;}
  if(!replaced.insert(joint).second)return fail("Multiple MHW groups resolve to the same UVW joint: "+group.name);
  std::unordered_set<std::uint32_t> seen;
  for(const auto& e:group.entries){if(e.vertex>=count)return fail("MHW vertex index exceeds clothing mesh vertex count.");if(!seen.insert(e.vertex).second)return fail("Duplicate vertex in MHW group: "+group.name);}
  for(auto& list:vertices)std::erase_if(list,[joint](const auto& x){return x.jointIndex==joint;});
  for(const auto& e:group.entries)if(e.weight>0){vertices[e.vertex].push_back({joint,e.weight});++stats.assignedVertices;}
  ++stats.appliedGroups;
 }
 uvw::asset::SkinningData result;result.meshIndex=skin.meshIndex;result.resourceId=skin.resourceId;result.inverseBindMatrices=skin.inverseBindMatrices;result.extensions=skin.extensions;
 for(auto& list:vertices){std::sort(list.begin(),list.end(),[](const auto&a,const auto&b){return a.jointIndex<b.jointIndex;});result.addVertexInfluences(std::span<const uvw::asset::SkinInfluence>(list.data(),list.size()));}
 skin=std::move(result);if(statsOut)*statsOut=stats;if(errorOut)errorOut->clear();return true;
}
} // namespace uvw::import

#pragma once
#include <string>
#include <vector>
#include <map>
#include <functional>
#include <stdexcept>
#include <cmath>
#include <cctype>
#include <cstdlib>
#include <sstream>
#include <iomanip>
#include <algorithm>
namespace nvlisp {
struct Value {
 enum Kind {Nil, Number, String, Symbol, List, Pair, EntityRef, Selection, Object, SafeArray, Variant} kind=Nil;
 double number=0; std::string text; std::vector<Value> items;
 static Value num(double n){if(!std::isfinite(n))throw std::runtime_error("Nonfinite number");Value v;v.kind=Number;v.number=n;return v;}
 static Value str(std::string s,Kind k=String){Value v;v.kind=k;v.text=std::move(s);return v;}
 static Value list(std::vector<Value> a){Value v;if(!a.empty()){v.kind=List;v.items=std::move(a);}return v;}
 static Value cons(Value a,Value b){if(b.kind==Nil||b.kind==List){auto items=b.items;items.insert(items.begin(),std::move(a));return list(std::move(items));}Value v;v.kind=Pair;v.items={std::move(a),std::move(b)};return v;}
 static Value selection(std::vector<Value> a){Value v;v.kind=Selection;v.items=std::move(a);return v;}
 bool equals(const Value& b)const{if(kind!=b.kind||number!=b.number||text!=b.text||items.size()!=b.items.size())return false;for(size_t i=0;i<items.size();++i)if(!items[i].equals(b.items[i]))return false;return true;}
 Value car()const{if(kind==Nil)return {};if(kind!=List&&kind!=Pair)throw std::runtime_error("List or pair expected");return items.front();}
 Value cdr()const{if(kind==Nil)return {};if(kind==Pair)return items[1];if(kind!=List)throw std::runtime_error("List or pair expected");return list(std::vector<Value>(items.begin()+1,items.end()));}
 bool truth()const{return kind!=Nil;}
 double numeric()const{if(kind!=Number)throw std::runtime_error("Number expected");return number;}
 std::string string()const{if(kind!=String)throw std::runtime_error("String expected");return text;}
 std::string repr()const{if(kind==Nil)return "nil";if(kind==Number){std::ostringstream s;s<<std::setprecision(15)<<number;return s.str();}if(kind==String||kind==Symbol)return text;if(kind==EntityRef)return "<Entity "+text+">";if(kind==Object)return "<NV-CAD object "+text+">";if(kind==SafeArray)return "<SafeArray>";if(kind==Variant)return "<Variant>";if(kind==Selection)return "<Selection "+std::to_string(items.size())+">";if(kind==Pair)return "("+items[0].repr()+" . "+items[1].repr()+")";std::string r="(";for(auto& x:items){if(r.size()>1)r+=' ';r+=x.repr();}return r+")";}
};
using V=Value;using Args=std::vector<V>;
inline std::string upper(std::string s){for(auto& c:s)c=char(std::toupper(static_cast<unsigned char>(c)));return s;}
struct Parser {
 const std::string& s;size_t i=0;int count=0;
 void ws(){while(i<s.size()){if(std::isspace(static_cast<unsigned char>(s[i])))++i;else if(s[i]==';'){while(i<s.size()&&s[i]!='\n')++i;}else break;}}
 V read(int depth=0){ws();if(depth>128||++count>50000)throw std::runtime_error("LISP parse limit");if(i==s.size())throw std::runtime_error("Unexpected end of expression");char c=s[i++];if(c=='('){Args a;ws();while(i<s.size()&&s[i]!=')'){auto v=read(depth+1);ws();if(v.kind==V::Symbol&&v.text=="."){if(a.empty())throw std::runtime_error("Invalid dotted pair");auto tail=read(depth+1);ws();if(i==s.size()||s[i]!=')')throw std::runtime_error("Invalid dotted pair");++i;for(auto k=a.rbegin();k!=a.rend();++k)tail=V::cons(*k,tail);return tail;}a.push_back(std::move(v));}if(i==s.size())throw std::runtime_error("Missing )");++i;return V::list(a);}if(c==')')throw std::runtime_error("Unexpected )");if(c=='\'')return V::list({V::str("QUOTE",V::Symbol),read(depth+1)});if(c=='"'){std::string t;while(i<s.size()){char x=s[i++];if(x=='"')return V::str(t);if(x=='\\'&&i<s.size()){x=s[i++];if(x=='n')x='\n';else if(x=='t')x='\t';else if(x!='\\'&&x!='"')t+='\\';}t+=x;}throw std::runtime_error("Unterminated string");}std::string t(1,c);while(i<s.size()&&!std::isspace(static_cast<unsigned char>(s[i]))&&s[i]!='('&&s[i]!=')'&&s[i]!=';'&&s[i]!='\'')t+=s[i++];char* end=nullptr;double n=std::strtod(t.c_str(),&end);if(end!=t.c_str()&&*end=='\0')return V::num(n);t=upper(t);if(t=="NIL")return {};return V::str(t,V::Symbol);}
 Args all(){Args a;ws();while(i<s.size()){a.push_back(read());ws();}return a;}
};
class Engine {
 struct Function{Args params,body;};std::map<std::string,V> vars;std::map<std::string,Function> funcs;std::vector<std::map<std::string,V>> frames;int steps=0,depth=0;
 static void need(bool ok,const std::string& msg){if(!ok)throw std::runtime_error(msg);}
 static V yes(bool b){return b?V::str("T",V::Symbol):V{};}
 V lookup(const std::string& s){if(s=="T")return yes(true);if(s=="PI")return V::num(3.14159265358979323846);static const std::map<std::string,int> constants{{"VLAX-VBEMPTY",0},{"VLAX-VBNULL",1},{"VLAX-VBINTEGER",2},{"VLAX-VBLONG",3},{"VLAX-VBSINGLE",4},{"VLAX-VBDOUBLE",5},{"VLAX-VBSTRING",8},{"VLAX-VBOBJECT",9},{"VLAX-VBBOOLEAN",11},{"VLAX-VBVARIANT",12},{"VLAX-VBARRAY",8192}};auto k=constants.find(s);if(k!=constants.end())return V::num(k->second);if(s==":VLAX-TRUE")return V::str("T",V::Symbol);if(s==":VLAX-FALSE")return {};for(auto i=frames.rbegin();i!=frames.rend();++i){auto j=i->find(s);if(j!=i->end())return j->second;}auto j=vars.find(s);return j==vars.end()?V{}:j->second;}
 void assign(const std::string& s,V v){for(auto i=frames.rbegin();i!=frames.rend();++i){auto j=i->find(s);if(j!=i->end()){j->second=std::move(v);return;}}vars[s]=std::move(v);}
 V seq(const Args& a,size_t from=0){V r;for(size_t i=from;i<a.size();++i)r=eval(a[i]);return r;}
 V call(const std::string& op,const Args& a){auto f=funcs.find(op);if(f!=funcs.end()){Function fn=f->second;std::map<std::string,V> frame;size_t i=0;bool local=false;for(auto& p:fn.params){if(p.text=="/"){local=true;continue;}if(local)frame[p.text]={};else{need(i<a.size(),"Too few arguments: "+op);frame[p.text]=a[i++];}}need(i==a.size(),"Too many arguments: "+op);frames.push_back(std::move(frame));try{auto r=seq(fn.body);frames.pop_back();return r;}catch(...){frames.pop_back();throw;}}
 if(op=="LIST")return V::list(a);
 if(op=="CAR"||op=="CDR"||op=="CADR"||op=="CADDR"||op=="CAAR"||op=="CDAR"||op=="CADAR"||op=="CDDR"){need(a.size()==1,"One list expected");V r=a[0];for(size_t j=op.size()-2;j>0;--j)r=op[j]=='A'?r.car():r.cdr();return r;}
 if(op=="LENGTH"||op=="VL-LIST-LENGTH"||op=="REVERSE"){need(a.size()==1&&(a[0].kind==V::List||a[0].kind==V::Nil),"Proper list expected");auto r=a[0].items;if(op=="REVERSE"){std::reverse(r.begin(),r.end());return V::list(r);}return V::num(double(r.size()));}
 if(op=="CONS"){need(a.size()==2,"CONS expects two arguments");return V::cons(a[0],a[1]);}
 if(op=="APPEND"){Args r;for(auto& v:a){need(v.kind==V::List||v.kind==V::Nil,"Proper list expected");need(r.size()+v.items.size()<=100000,"List size limit");r.insert(r.end(),v.items.begin(),v.items.end());}return V::list(r);}
 if(op=="ASSOC"||op=="MEMBER"||op=="NTH"||op=="SUBST"){need(a.size()==(op=="SUBST"?3u:2u),"Invalid list arguments");const auto& l=a.back();need(l.kind==V::List||l.kind==V::Nil,"Proper list expected");if(op=="NTH"){double n=a[0].numeric();return n>=0&&n<l.items.size()&&std::floor(n)==n?l.items[size_t(n)]:V{};}if(op=="SUBST"){auto r=l.items;for(auto& v:r)if(v.equals(a[1]))v=a[0];return V::list(r);}for(size_t j=0;j<l.items.size();++j){const auto& v=l.items[j];if(op=="ASSOC"){if((v.kind==V::List||v.kind==V::Pair)&&v.car().equals(a[0]))return v;}else if(v.equals(a[0]))return V::list(Args(l.items.begin()+j,l.items.end()));}return {};}
 if(op=="EQ"||op=="EQUAL"){need(a.size()==2|| (op=="EQUAL"&&a.size()==3),"Invalid equality arguments");if(a.size()==3&&a[0].kind==V::Number&&a[1].kind==V::Number)return yes(std::abs(a[0].number-a[1].number)<=a[2].numeric());return yes(a[0].equals(a[1]));}
 if(op=="ATOM"||op=="LISTP"||op=="NUMBERP"){need(a.size()==1,"One argument expected");bool list=a[0].kind==V::List||a[0].kind==V::Pair;return yes(op=="ATOM"?!list:op=="LISTP"?(list||a[0].kind==V::Nil):a[0].kind==V::Number);}
 if(op=="MAPCAR"||op=="APPLY"){need(a.size()==2&&a[0].kind==V::Symbol&&(a[1].kind==V::List||a[1].kind==V::Nil),"Expected quoted function and proper list");if(op=="APPLY")return call(a[0].text,a[1].items);Args r;for(auto& v:a[1].items){need(++steps<=100000,"LISP execution limit");r.push_back(call(a[0].text,{v}));}return V::list(r);}
 if(op=="NOT"||op=="NULL"){need(a.size()==1,"One argument expected");return yes(!a[0].truth());}
 if(op=="+"||op=="-"||op=="*"||op=="/"){need(!a.empty()||op=="+"||op=="*","Number expected");double n=op=="*"?1:0;size_t i=0;if(op=="-"||op=="/"){n=a[0].numeric();i=1;if(a.size()==1){if(op=="/")need(n!=0,"Division by zero");return V::num(op=="-"?-n:1/n);}}for(;i<a.size();++i){double x=a[i].numeric();if(op=="+")n+=x;else if(op=="-")n-=x;else if(op=="*")n*=x;else{need(x!=0,"Division by zero");n/=x;}}return V::num(n);}
 if(op=="1+"||op=="1-"||op=="ABS"||op=="SQRT"||op=="SIN"||op=="COS"||op=="FIX"||op=="FLOAT"){need(a.size()==1,"One number expected");double n=a[0].numeric();return V::num(op=="1+"?n+1:op=="1-"?n-1:op=="ABS"?std::abs(n):op=="SQRT"?std::sqrt(n):op=="SIN"?std::sin(n):op=="COS"?std::cos(n):op=="FIX"?std::trunc(n):n);}
 if(op=="="||op=="/="||op=="<"||op==">"||op=="<="||op==">="){need(a.size()==2,"Two arguments expected");if(op=="="||op=="/="){bool eq=a[0].equals(a[1]);return yes(op=="="?eq:!eq);}double x=a[0].numeric(),y=a[1].numeric();return yes(op=="<"?x<y:op==">"?x>y:op=="<="?x<=y:x>=y);}
 if(op=="STRCASE"){need(a.size()==1||a.size()==2,"Invalid STRCASE");auto r=a[0].string();if(a.size()==2&&a[1].truth()){for(auto& c:r)c=char(std::tolower(static_cast<unsigned char>(c)));}else r=upper(r);return V::str(r);}
 if(op=="STRLEN"){need(a.size()==1,"One string expected");return V::num(double(a[0].string().size()));}
 if(op=="SUBSTR"){need(a.size()==2||a.size()==3,"Invalid SUBSTR");auto r=a[0].string();double i=a[1].numeric(),n=a.size()==3?a[2].numeric():double(r.size());need(i>=1&&n>=0&&std::floor(i)==i&&std::floor(n)==n,"Invalid substring index");if(i>r.size())return V::str("");return V::str(r.substr(size_t(i-1),size_t(std::min(n,double(r.size())))));}
 if(op=="ATOF"||op=="ATOI"){need(a.size()==1,"One string expected");auto r=a[0].string();double n=std::strtod(r.c_str(),nullptr);return V::num(op=="ATOI"?std::trunc(n):n);}
 if(op=="VL-PRINC-TO-STRING"){need(a.size()==1,"One value expected");return V::str(a[0].repr());}
 if(op=="VL-STRING-SEARCH"){need(a.size()==2||a.size()==3,"Invalid VL-STRING-SEARCH");auto target=a[1].string();double start=a.size()==3?a[2].numeric():0;need(start>=0&&std::floor(start)==start,"Invalid search start");if(start>target.size())return {};auto i=target.find(a[0].string(),size_t(start));return i==std::string::npos?V{}:V::num(double(i));}
 if(op=="STRCAT"){std::string r;for(auto& v:a)r+=v.string();return V::str(r);}if(op=="ITOA"){need(a.size()==1,"One number expected");return V::str(V::num(std::trunc(a[0].numeric())).repr());}
 if(host)return host(op,a);throw std::runtime_error("Unsupported function: "+op);}
 V eval(const V& v){need(++steps<=100000,"LISP execution limit");need(depth<128,"LISP recursion limit");struct Guard{int& d;Guard(int& x):d(x){++d;}~Guard(){--d;}} guard(depth);if(v.kind==V::Symbol)return lookup(v.text);if(v.kind!=V::List)return v;auto& a=v.items;need(a[0].kind==V::Symbol,"Function name expected");auto op=a[0].text;
 if(op=="QUOTE"){need(a.size()==2,"QUOTE expects one argument");return a[1];}if(op=="PROGN")return seq(a,1);if(op=="IF"){need(a.size()==3||a.size()==4,"Invalid IF");return eval(a[1]).truth()?eval(a[2]):a.size()==4?eval(a[3]):V{};}
 if(op=="COND"){for(size_t j=1;j<a.size();++j){need(a[j].kind==V::List,"Invalid COND clause");const auto& clause=a[j].items;auto test=eval(clause.front());if(test.truth())return clause.size()==1?test:seq(clause,1);}return {};}
 if(op=="FOREACH"){need(a.size()>=3&&a[1].kind==V::Symbol,"Invalid FOREACH");auto l=eval(a[2]);need(l.kind==V::List||l.kind==V::Nil,"Proper list expected");V r;for(auto& v:l.items){need(++steps<=100000,"LISP execution limit");assign(a[1].text,v);r=seq(a,3);}return r;}
 if(op=="SETQ"){need(a.size()>=3&&a.size()%2==1,"Invalid SETQ");V r;for(size_t i=1;i<a.size();i+=2){need(a[i].kind==V::Symbol,"Symbol expected");r=eval(a[i+1]);assign(a[i].text,r);}return r;}
 if(op=="DEFUN"){need(a.size()>=4&&a[1].kind==V::Symbol&&(a[2].kind==V::List||a[2].kind==V::Nil),"Invalid DEFUN");for(auto& p:a[2].items)need(p.kind==V::Symbol,"Invalid parameter");funcs[a[1].text]={a[2].items,Args(a.begin()+3,a.end())};return a[1];}
 if(op=="REPEAT"){need(a.size()>=2,"Invalid REPEAT");double n=eval(a[1]).numeric();need(n>=0&&n<=10000&&std::floor(n)==n,"Invalid repeat count");V r;for(int i=0;i<int(n);++i)r=seq(a,2);return r;}if(op=="WHILE"){need(a.size()>=2,"Invalid WHILE");V r;while(eval(a[1]).truth())r=seq(a,2);return r;}
 if(op=="AND"||op=="OR"){for(size_t i=1;i<a.size();++i){bool b=eval(a[i]).truth();if(op=="AND"&&!b)return {};if(op=="OR"&&b)return yes(true);}return yes(op=="AND");}
 Args args;for(size_t i=1;i<a.size();++i)args.push_back(eval(a[i]));return call(op,args);}
 public:
 std::function<V(const std::string&,const Args&)> host;
 std::vector<std::string> commands()const{std::vector<std::string> r;for(auto& f:funcs)if(f.first.rfind("C:",0)==0)r.push_back(f.first.substr(2));return r;}
 bool hasCommand(const std::string& s)const{return funcs.count("C:"+upper(s))!=0;}
 V run(const std::string& s){need(s.size()<=1024*1024,"LISP file exceeds 1 MiB");auto expressions=Parser{s}.all();steps=depth=0;return seq(expressions);}
 V nested(const std::string& s,const std::map<std::string,V>& bindings){need(s.size()<=65536,"Action limit");auto expressions=Parser{s}.all();frames.push_back(bindings);try{auto r=seq(expressions);frames.pop_back();return r;}catch(...){frames.pop_back();throw;}}
 V command(const std::string& s){steps=depth=0;return call("C:"+upper(s),{});}
};
}

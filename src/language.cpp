#include "language.hpp"
#include <algorithm>
#include <fstream>
#include <shlobj.h>

namespace lingua {
namespace fs=std::filesystem;
fs::path dictionaryPath(){PWSTR p=nullptr; if(FAILED(SHGetKnownFolderPath(FOLDERID_LocalAppData,0,nullptr,&p)))return {};fs::path out=fs::path(p)/L"Lingua"/L"dictionary.tsv";CoTaskMemFree(p);return out;}
bool Dictionary::add(Row row){
    unsigned n=0;for(auto& x:row){x=trim(x);if(x.size()>128||std::any_of(x.begin(),x.end(),[](wchar_t c){return c<32||c==127;}))return false;n+=!x.empty();}
    if(!n||rows.size()>=2048||std::find(rows.begin(),rows.end(),row)!=rows.end())return false;
    rows.push_back(std::move(row));return true;
}
bool Dictionary::load(const fs::path& p){
    std::error_code e; if(!fs::exists(p,e)){if(e)return false; rows.clear();return true;}if(fs::file_size(p,e)>4*1024*1024||e)return false;
    std::ifstream in(p,std::ios::binary);if(!in)return false; Dictionary next;std::string line;
    while(std::getline(in,line)){if(!line.empty()&&line.back()=='\r')line.pop_back();Row r;size_t start=0;
        for(size_t i=0;i<4;i++){size_t stop=line.find('\t',start);if((stop==line.npos)!=(i==3))return false;auto v=std::string_view(line).substr(start,stop==line.npos?stop:stop-start);r[i]=wide(v);if(!v.empty()&&r[i].empty())return false;start=stop+1;}
        if(!next.add(std::move(r)))return false;
    }if(!in.eof())return false;rows.swap(next.rows);return true;
}
bool Dictionary::save(const fs::path& p) const {
    if(p.empty())return false;std::error_code e;fs::create_directories(p.parent_path(),e);if(e)return false;
    auto tmp=p;tmp+=L".tmp";std::ofstream f(tmp,std::ios::binary|std::ios::trunc);if(!f)return false;
    for(auto& row:rows){for(size_t i=0;i<4;i++){if(i)f.put('\t');f<<utf8(row[i]);}f.put('\n');}f.close();
    if(f && MoveFileExW(tmp.c_str(),p.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))return true;
    fs::remove(tmp,e);return false;
}
static constexpr const wchar_t* phrases[][4]={
 {L"hello",L"привет",L"cześć",L"привіт"},{L"good morning",L"доброе утро",L"dzień dobry",L"доброго ранку"},
 {L"good evening",L"добрый вечер",L"dobry wieczór",L"добрий вечір"},{L"thank you",L"спасибо",L"dziękuję",L"дякую"},
 {L"see you soon",L"до скорого",L"do zobaczenia",L"до зустрічі"},{L"please",L"пожалуйста",L"proszę",L"будь ласка"},
 {L"yes",L"да",L"tak",L"так"},{L"no",L"нет",L"nie",L"ні"},{L"tomorrow",L"завтра",L"jutro",L"завтра"},
 {L"today",L"сегодня",L"dzisiaj",L"сьогодні"},{L"welcome",L"добро пожаловать",L"witamy",L"ласкаво просимо"},
 {L"good night",L"спокойной ночи",L"dobranoc",L"на добраніч"},{L"how are you",L"как дела",L"jak się masz",L"як справи"},
 {L"meeting",L"встреча",L"spotkanie",L"зустріч"},{L"message",L"сообщение",L"wiadomość",L"повідомлення"},
 {L"keyboard",L"клавиатура",L"klawiatura",L"клавіатура"},{L"translation",L"перевод",L"tłumaczenie",L"переклад"}};
std::optional<std::wstring> Dictionary::lookup(Lang from,Lang to,std::wstring_view text)const{
    auto q=lower(trim(text));if(q.empty())return {};size_t a=size_t(from),b=size_t(to);
    auto find=[&]() -> std::wstring {for(auto i=rows.rbegin();i!=rows.rend();++i)if(!(*i)[b].empty()&&lower((*i)[a])==q)return (*i)[b];for(auto& r:phrases)if(q==r[a])return r[b];return {};};
    auto hit=find();if(!hit.empty())return hit;
    std::wstring end;while(!q.empty()&&wcschr(L".!?,;:",q.back())){end.insert(end.begin(),q.back());q.pop_back();}if(!q.empty()&&!end.empty()&&!(hit=find()).empty())return hit+end;return {};
}
// Short ranked phrases provide both vocabulary and conditional next-word weights.
static constexpr const wchar_t* corpus[]={
 L"good morning|thank you very much|how are you|see you tomorrow|have a good day|send me the message|please let me know|we can meet tomorrow|the meeting starts today|hello world|I would like to know|I am working on the project|the next step|have a nice weekend|let us know when you are ready|what time is the meeting|could you please help me|looking forward to hearing from you|translation language keyboard settings document example information important available request response hello help helpful friend work working schedule tomorrow afternoon evening development application",
 L"доброе утро|большое спасибо|как дела|до скорого|хорошего дня|до встречи завтра|отправь мне сообщение|дай мне знать|мы можем встретиться завтра|встреча сегодня утром|привет мир|я работаю над проектом|следующий шаг|спасибо за помощь|в какое время начало встречи|когда будет готов документ|отличных выходных|можно задать вопрос|добрый день|пожалуйста напишите мне|перевод язык клавиатура настройки документ пример информация важный доступный запрос ответ привет приветствие проект работа рабочий расписание сегодня завтра вечером приложение разработка",
 L"dzień dobry|bardzo dziękuję|jak się masz|do zobaczenia jutro|miłego dnia|wyślij mi wiadomość|daj mi znać|możemy spotkać się jutro|spotkanie zaczyna się dzisiaj|witaj świecie|pracuję nad projektem|następny krok|dziękuję za pomoc|o której godzinie zaczyna się spotkanie|miłego weekendu|proszę napisać wiadomość|do usłyszenia|dobry wieczór|tłumaczenie język klawiatura ustawienia dokument przykład informacja ważny dostępny pytanie odpowiedź cześć przyjaciel praca harmonogram dzisiaj jutro wieczorem aplikacja programowanie",
 L"доброго ранку|щиро дякую|як справи|до зустрічі завтра|гарного дня|надішли мені повідомлення|дай мені знати|ми можемо зустрітися завтра|зустріч починається сьогодні|привіт світе|я працюю над проєктом|наступний крок|дякую за допомогу|о котрій годині починається зустріч|гарних вихідних|будь ласка напишіть мені|добрий вечір|переклад мова клавіатура налаштування документ приклад інформація важливий доступний запит відповідь привіт привітання проєкт робота робочий розклад сьогодні завтра ввечері застосунок розробка"};
struct Entry{std::wstring w,prev;int rank;};
static const auto& vocabulary(){static const auto v=[](){std::array<std::vector<Entry>,4> out;for(size_t l=0;l<4;l++){std::wstring_view s(corpus[l]);std::wstring prev;int rank=96;while(!s.empty()){auto i=s.find_first_of(L" |");auto w=lower(s.substr(0,i));out[l].push_back({w,prev,rank});prev=w;if(i==s.npos)break;if(s[i]==L'|'){prev.clear();rank=std::max(1,rank-3);}s.remove_prefix(i+1);}}return out;}();return v;}
static int editDistance(std::wstring_view a,std::wstring_view b){
    if(a.size()>48||b.size()>48||std::abs(int(a.size())-int(b.size()))>2)return 99;
    int r[3][50]{};for(size_t j=0;j<=b.size();j++)r[0][j]=int(j);
    for(size_t i=1;i<=a.size();i++){auto* now=r[i%3];auto* last=r[(i+2)%3];now[0]=int(i);for(size_t j=1;j<=b.size();j++){now[j]=std::min({last[j]+1,now[j-1]+1,last[j-1]+(a[i-1]!=b[j-1])});if(i>1&&j>1&&a[i-1]==b[j-2]&&a[i-2]==b[j-1])now[j]=std::min(now[j],r[(i+1)%3][j-2]+1);}}return r[a.size()%3][b.size()];}
std::vector<std::wstring> suggest(Lang lang,const Tail& t,DWORD flags,const Dictionary& d){
    if(!(flags&T9)||t.prefix.size()>48)return {};auto q=lower(t.prefix),prev=lower(t.previous);std::vector<std::pair<int,std::wstring>> top;
    auto count=[&](const std::wstring& w,int freq,bool ctx){if(w.empty()||w==q||w.size()>48)return;int score=0;
        if(q.empty()){if(!(flags&Predict)||!ctx)return;score=500;}
        else if((flags&Complete)&&w.starts_with(q))score=420-int(w.size()-q.size())*4;
        else if((flags&Correct)&&q.size()>2){int e=editDistance(q,w);if(e>(q.size()>6?2:1))return;score=305-42*e;}else return;
        score+=freq+(ctx?180:0);for(auto& p:top)if(p.second==w){p.first=std::max(score,p.first);return;}top.emplace_back(score,w);};
    for(auto& e:vocabulary()[size_t(lang)])count(e.w,e.rank,!prev.empty()&&prev==e.prev);
    for(auto& r:d.rows)count(lower(r[size_t(lang)]),145,false);
    std::sort(top.begin(),top.end(),[](auto& a,auto& b){return a.first!=b.first?a.first>b.first:a.second<b.second;});std::vector<std::wstring> out;
    for(size_t i=0;i<std::min<size_t>(3,top.size());i++){auto w=top[i].second;if(!t.prefix.empty()&&IsCharUpperW(t.prefix.front()))CharUpperBuffW(w.data(),1);out.push_back(std::move(w));}return out;
}
}

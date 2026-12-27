#pragma once

// Original, self-contained rule-based English text/phoneme formant synthesiser.
// No code, tables, recordings or assets from SAM or other speech engines.
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

namespace transform::speak
{
inline constexpr int maxTextLength=512;
inline constexpr std::size_t maxPhones=4096;
inline constexpr const char* defaultText="Hello. This is Transform.";
enum Index : std::size_t { pitch,speed,mouth,throat,expression,breath,highCut,level,robot,voiceCharacter,sibilance,count };
struct Parameter { const char* id;const char* name;const char* fullName;const char* help;const char* unit;float low,high,step,initial,skew; };
inline constexpr std::array<Parameter,count> info{{
    {"speakPitch","PITCH","Speech Pitch","Shift the generated voice pitch independently of its speaking speed.","st",-24,24,.1f,0,1},
    {"speakSpeed","SPEED","Speaking Speed","Change phoneme duration; higher values speak faster.","%",25,250,1,100,.75f},
    {"speakMouth","MOUTH","Mouth Resonance","Strongly shift mouth resonance and vowel brightness without changing the note pitch.","%",-100,100,.1f,0,1},
    {"speakThroat","THROAT","Throat Resonance","Shift the lower vocal tract resonances independently of pitch.","%",-100,100,.1f,0,1},
    {"speakExpression","EXPR","Expression","Amount of speech inflection, syllable emphasis and sung vibrato; high settings are deliberately exaggerated.","%",0,100,.1f,45,1},
    {"speakBreath","BREATH","Breath","Add aspiration and noise to voiced phonemes.","%",0,100,.1f,12,1},
    {"speakHighCut","HI CUT","High Cut","Low-pass filter for the generated voice.","Hz",800,16000,1,8500,.5f},
    {"speakLevel","LEVEL","Speech Level","Adjust the generated voice output level. The main Mix controls dry/wet balance.","dB",-36,6,.1f,0,1},
    {"speakRobot","ROBOT","Robot Character","0% is softer and less robotic; 50% is the original voice; 100% is a stronger mechanical buzz with steadier pitch.","%",0,100,.1f,50,1},
    {"speakVoice","VOICE","Voice Character","Negative values give a deeper, more masculine character; positive values a brighter, more feminine one. In Sing mode the note pitch stays unchanged.","%",-100,100,.1f,0,1},
    {"speakSibilance","SIB","Sibilance","Reduce sharp S and Z consonants at their source, with gentler reduction of SH, ZH, CH and JH. Leaves vowel pitch and tone intact. 0% is unchanged.","%",0,100,.1f,0,1}
}};
using Controls=std::array<float,count>;
enum class Phone : std::uint8_t
{
    pause, aa, ae, ah, ao, aw, ay, eh, er, ey, ih, iy, ow, oy, uh, uw,
    b,ch,d,dh,f,g,h,jh,k,l,m,n,ng,p,r,s,sh,t,th,v,w,y,z,zh, rest, question, count
};
struct Symbol { std::string_view name; Phone phone; };
inline constexpr Symbol symbols[]{
    {"AA",Phone::aa},{"AE",Phone::ae},{"AH",Phone::ah},{"AX",Phone::ah},{"AO",Phone::ao},
    {"AW",Phone::aw},{"AY",Phone::ay},{"EH",Phone::eh},{"ER",Phone::er},{"EY",Phone::ey},
    {"IH",Phone::ih},{"IX",Phone::ih},{"IY",Phone::iy},{"OW",Phone::ow},{"OH",Phone::ow},
    {"OY",Phone::oy},{"UH",Phone::uh},{"UW",Phone::uw},{"UX",Phone::uw},
    {"CH",Phone::ch},{"DH",Phone::dh},{"TH",Phone::th},{"SH",Phone::sh},{"ZH",Phone::zh},
    {"JH",Phone::jh},{"NG",Phone::ng},{"HH",Phone::h},{"/H",Phone::h},
    {"B",Phone::b},{"D",Phone::d},{"F",Phone::f},{"G",Phone::g},{"H",Phone::h},
    {"J",Phone::jh},{"K",Phone::k},{"L",Phone::l},{"M",Phone::m},{"N",Phone::n},
    {"P",Phone::p},{"R",Phone::r},{"S",Phone::s},{"T",Phone::t},{"V",Phone::v},
    {"W",Phone::w},{"Y",Phone::y},{"Z",Phone::z},{"Q",Phone::pause}
};
struct Program
{
    std::array<std::uint16_t,maxPhones> phones{};
    std::size_t size=0;
    void add(Phone p,unsigned stress=0) noexcept
    {
        if(size<phones.size()) phones[size++]=static_cast<std::uint16_t>(static_cast<unsigned>(p)|(std::min(stress,9u)<<8));
    }
};
inline Phone phoneOf(std::uint16_t token) noexcept { return static_cast<Phone>(token&255u); }
inline unsigned stressOf(std::uint16_t token) noexcept { return (token>>8)&15u; }
inline bool isVowel(Phone p) noexcept {return p>=Phone::aa&&p<=Phone::uw;}
inline char upperAscii(char c) noexcept { return c>='a'&&c<='z'?static_cast<char>(c-'a'+'A'):c; }
inline bool letter(char c) noexcept {return c>='A'&&c<='Z';}
inline bool vowel(char c) noexcept {return c=='A'||c=='E'||c=='I'||c=='O'||c=='U'||c=='Y';}
inline bool digit(char c) noexcept {return c>='0'&&c<='9';}
inline std::string uppercase(std::string_view text)
{
    std::string r; r.reserve(text.size());
    for(char c:text) r.push_back(upperAscii(c));
    return r;
}
inline bool starts(std::string_view s,std::size_t at,std::string_view pattern) noexcept
{ return at<=s.size()&&s.substr(at,pattern.size())==pattern; }
inline void phonemes(std::string_view text,Program& result)
{
    const auto upper=uppercase(text);
    const std::string_view s(upper);
    unsigned pendingStress=0;
    for(std::size_t i=0;i<s.size()&&result.size<maxPhones;)
    {
        const char c=s[i];
        if(digit(c)){pendingStress=static_cast<unsigned>(c-'0');++i;continue;}
        if(c==','||c==';'||c==':'){result.add(Phone::pause);++i;continue;}
        if(c=='.'||c=='!'||c=='?'){result.add(c=='?'?Phone::question:Phone::rest);++i;continue;}
        bool matched=false;
        for(const auto& symbol:symbols)
        {
            if(!starts(s,i,symbol.name))continue;
            i+=symbol.name.size();
            unsigned stress=pendingStress;pendingStress=0;
            if(i<s.size()&&digit(s[i])){stress=static_cast<unsigned>(s[i]-'0');++i;}
            result.add(symbol.phone,stress);matched=true;break;
        }
        if(!matched)++i;
    }
}
struct Word { std::string_view spelling,sounds; };
// Original small exception lexicon for frequent irregular words and
// synthesis vocabulary; regular words use contextual grapheme rules below.
inline constexpr Word exceptions[]{
    {"A","AH"},{"AN","AE N"},{"THE","DH AH"},{"THIS","DH IH S"},{"THAT","DH AE T"},{"THESE","DH IY Z"},{"THOSE","DH OW Z"},
    {"THERE","DH EH R"},{"THEIR","DH EH R"},{"THEY","DH EY"},{"THEM","DH EH M"},{"THEN","DH EH N"},{"THAN","DH AE N"},
    {"I","AY"},{"YOU","Y UW"},{"YOUR","Y AO R"},{"YOU'RE","Y AO R"},{"ME","M IY"},{"MY","M AY"},{"WE","W IY"},{"OUR","AW ER"},
    {"HE","HH IY"},{"SHE","SH IY"},{"IT","IH T"},{"ITS","IH T S"},{"IS","IH Z"},{"ARE","AA R"},{"WAS","W AH Z"},{"WERE","W ER"},
    {"BE","B IY"},{"BEEN","B IH N"},{"AM","AE M"},{"HAVE","HH AE V"},{"HAS","HH AE Z"},{"HAD","HH AE D"},
    {"DO","D UW"},{"DOES","D AH Z"},{"DONE","D AH N"},{"DOING","D UW IH NG"},{"DON'T","D OW N T"},{"CAN'T","K AE N T"},
    {"COULD","K UH D"},{"WOULD","W UH D"},{"SHOULD","SH UH D"},{"WILL","W IH L"},{"WHAT","W AH T"},{"WHO","HH UW"},
    {"WHEN","W EH N"},{"WHERE","W EH R"},{"WHY","W AY"},{"HOW","HH AW"},{"WHICH","W IH CH"},{"WITH","W IH DH"},
    {"OF","AH V"},{"TO","T UW"},{"FROM","F R AH M"},{"FOR","F AO R"},{"AND","AE N D"},{"OR","AO R"},{"AS","AE Z"},
    {"AT","AE T"},{"IN","IH N"},{"ON","AA N"},{"OUT","AW T"},{"UP","AH P"},{"DOWN","D AW N"},{"NO","N OW"},{"NOT","N AA T"},
    {"YES","Y EH S"},{"ONE","W AH N"},{"TWO","T UW"},{"THREE","TH R IY"},{"FOUR","F AO R"},{"FIVE","F AY V"},
    {"SIX","S IH K S"},{"SEVEN","S EH V AH N"},{"EIGHT","EY T"},{"NINE","N AY N"},{"ZERO","Z IH R OW"},
    {"TEN","T EH N"},{"FIRST","F ER S T"},{"SECOND","S EH K AH N D"},{"THIRD","TH ER D"},
    {"HELLO","HH EH L OW1"},{"WORLD","W ER L D"},{"TRANSFORM","T R AE N S F AO1 R M"},{"SPEAK","S P IY K"},
    {"SPEECH","S P IY CH"},{"VOICE","V OY S"},{"VOICES","V OY S IH Z"},{"VOCAL","V OW1 K AH L"},
    {"ROBOT","R OW1 B AA T"},{"ROBOTIC","R OW B AA1 T IH K"},{"MUSIC","M Y UW1 Z IH K"},{"SYNTH","S IH N TH"},
    {"SYNTHESISER","S IH1 N TH AH S AY Z ER"},{"SYNTHESIZER","S IH1 N TH AH S AY Z ER"},
    {"SYNTHETIC","S IH N TH EH1 T IH K"},{"SAMPLE","S AE1 M P AH L"},{"AUDIO","AO1 D IY OW"},
    {"MIDI","M IH1 D IY"},{"DEAD","D EH D"},{"CHANNEL","CH AE1 N AH L"},{"THANK","TH AE NG K"},{"THANKS","TH AE NG K S"},
    {"PLEASE","P L IY Z"},{"GOOD","G UH D"},{"FOOD","F UW D"},{"LOOK","L UH K"},{"BOOK","B UH K"},
    {"WATER","W AO1 T ER"},{"PEOPLE","P IY1 P AH L"},{"LITTLE","L IH1 T AH L"},{"OTHER","AH1 DH ER"},
    {"ANOTHER","AH N AH1 DH ER"},{"LOVE","L AH V"},{"MOVE","M UW V"},{"COME","K AH M"},{"SOME","S AH M"},
    {"KNOW","N OW"},{"JUST","JH AH S T"},{"THROUGH","TH R UW"},{"THOUGH","DH OW"},{"ENOUGH","IH N AH1 F"},
    {"TOUGH","T AH F"},{"ROUGH","R AH F"},{"LAUGH","L AE F"},{"NIGHT","N AY T"},{"LIGHT","L AY T"},
    {"EYE","AY"},{"EYES","AY Z"},{"EAR","IH R"},{"HEAR","HH IH R"},{"HEART","HH AA R T"},
    {"WANT","W AA N T"},{"SAID","S EH D"},{"SAYS","S EH Z"},{"GIVE","G IH V"},{"LIVE","L IH V"},
    {"AGAIN","AH G EH1 N"},{"EVERY","EH1 V R IY"},{"EVERYTHING","EH1 V R IY TH IH NG"},
    {"BEAUTIFUL","B Y UW1 T AH F AH L"},{"APPROPRIATE","AH P R OW1 P R IY AH T"},{"COMPUTER","K AH M P Y UW1 T ER"},
    {"WELCOME","W EH1 L K AH M"},{"READY","R EH1 D IY"},{"TEST","T EH S T"},{"TESTING","T EH S T IH NG"},
    {"EFFECT","IH F EH1 K T"},{"BUFFER","B AH1 F ER"},{"GRAIN","G R EY N"},{"PITCH","P IH CH"},
    {"HARMONY","HH AA1 R M AH N IY"},{"GUITAR","G IH T AA1 R"},{"BASS","B EY S"},{"DRUM","D R AH M"},
    {"PLAY","P L EY"},{"STOP","S T AA P"},{"START","S T AA R T"},{"REPEAT","R IH P IY1 T"},
    {"REMEMBER","R IH M EH1 M B ER"},{"TODAY","T AH D EY1"},{"TOMORROW","T AH M AA1 R OW"}
};
inline bool lookup(std::string_view word,Program& p)
{
    for(const auto& entry:exceptions)
        if(word==entry.spelling){phonemes(entry.sounds,p);return true;}
    return false;
}
inline void wordPhones(std::string_view word,Program& p)
{
    if(word.empty()||lookup(word,p))return;
    if(word.size()>2&&(word.back()=='S'))
    {
        const auto old=p.size;
        if(lookup(word.substr(0,word.size()-1),p))
        {
            const auto last=p.size>old?phoneOf(p.phones[p.size-1]):Phone::pause;
            if(last==Phone::s||last==Phone::z||last==Phone::sh||last==Phone::zh||last==Phone::ch||last==Phone::jh)p.add(Phone::ih);
            p.add(last==Phone::p||last==Phone::t||last==Phone::k||last==Phone::f||last==Phone::th?Phone::s:Phone::z);return;
        }
    }
    bool stressed=false;
    for(std::size_t i=0;i<word.size()&&p.size<maxPhones;)
    {
        const char c=word[i],prev=i?word[i-1]:' ',next=i+1<word.size()?word[i+1]:' ';
        const auto end=[&](std::size_t n){return i+n==word.size();};
        const auto has=[&](std::string_view x){return starts(word,i,x);};
        const auto emit=[&](Phone ph){p.add(ph,isVowel(ph)&&!stressed?1u:0u);if(isVowel(ph))stressed=true;};
        const auto pair=[&](std::string_view x,Phone ph){if(!has(x))return false;emit(ph);i+=x.size();return true;};
        const auto many=[&](std::string_view x,std::string_view sound){if(!has(x))return false;phonemes(sound,p);i+=x.size();return true;};
        if(c=='\''){++i;continue;}
        if(i==0&&(has("KN")||has("WR")||has("GN")||has("PS"))){++i;continue;}
        if(many("TION","SH AH N")||many("SION","ZH AH N")||many("CIAN","SH AH N")||many("TCH","CH")
            ||many("DGE","JH")||many("IGH","AY")||many("AUGH","AO")||many("OUGH","OW")
            ||many("QU","K W")||many("X","K S"))continue;
        if(pair("CH",Phone::ch)||pair("SH",Phone::sh)||pair("TH",Phone::th)||pair("PH",Phone::f)
            ||pair("NG",Phone::ng)||pair("WH",Phone::w)||pair("CK",Phone::k)||pair("EE",Phone::iy)
            ||pair("EA",Phone::iy)||pair("AI",Phone::ey)||pair("AY",Phone::ey)||pair("OA",Phone::ow)
            ||pair("OE",Phone::ow)||pair("OO",Phone::uw)||pair("OI",Phone::oy)||pair("OY",Phone::oy)
            ||pair("OU",Phone::aw)||pair("OW",end(2)?Phone::ow:Phone::aw)||pair("AU",Phone::ao)
            ||pair("AW",Phone::ao)||pair("ER",Phone::er)||pair("IR",Phone::er)||pair("UR",Phone::er))continue;
        if(many("AR","AA R")||many("OR","AO R")||many("AIR","EH R"))continue;
        if(has("LE")&&end(2)&&i>0&&!vowel(prev)){phonemes("AH L",p);i+=2;continue;}
        if(has("ED")&&end(2)&&i>0&&prev!='T'&&prev!='D'){emit(prev=='P'||prev=='K'||prev=='F'||prev=='S'?Phone::t:Phone::d);i+=2;continue;}
        if(c=='E'&&end(1)&&i>1&&!vowel(prev)){++i;continue;}
        if(i>0&&c==prev&&!vowel(c)){++i;continue;}
        const bool longVowel=(i+3==word.size()&&!vowel(next)&&word[i+2]=='E')
            ||(i+4==word.size()&&!vowel(next)&&word[i+2]=='E'&&word[i+3]=='S');
        switch(c)
        {
            case 'A':emit(longVowel?Phone::ey:Phone::ae);break;
            case 'E':emit(longVowel||end(1)?Phone::iy:Phone::eh);break;
            case 'I':emit(longVowel?Phone::ay:Phone::ih);break;
            case 'O':emit(longVowel||end(1)?Phone::ow:Phone::aa);break;
            case 'U':emit(longVowel?Phone::uw:Phone::ah);break;
            case 'Y':emit(i==0?Phone::y:end(1)?Phone::iy:Phone::ih);break;
            case 'B':emit(Phone::b);break;case 'C':emit(next=='E'||next=='I'||next=='Y'?Phone::s:Phone::k);break;
            case 'D':emit(Phone::d);break;case 'F':emit(Phone::f);break;
            case 'G':emit(next=='E'||next=='I'||next=='Y'?Phone::jh:Phone::g);break;
            case 'H':emit(Phone::h);break;case 'J':emit(Phone::jh);break;case 'K':emit(Phone::k);break;
            case 'L':emit(Phone::l);break;case 'M':emit(Phone::m);break;case 'N':emit(Phone::n);break;
            case 'P':emit(Phone::p);break;case 'Q':emit(Phone::k);break;case 'R':emit(Phone::r);break;
            case 'S':emit((vowel(prev)&&vowel(next))||(end(1)&&vowel(prev))?Phone::z:Phone::s);break;
            case 'T':emit(Phone::t);break;case 'V':emit(Phone::v);break;case 'W':emit(Phone::w);break;
            case 'Z':emit(Phone::z);break;default:break;
        }
        ++i;
    }
}
inline Program compile(std::string_view text,bool phonetic)
{
    Program p;
    if(phonetic){phonemes(text,p);return p;}
    const auto upper=uppercase(text);
    const std::string_view s(upper);
    constexpr std::array<std::string_view,10> numbers{{"ZERO","ONE","TWO","THREE","FOUR","FIVE","SIX","SEVEN","EIGHT","NINE"}};
    for(std::size_t i=0;i<s.size()&&p.size<maxPhones;)
    {
        if(letter(s[i]))
        {
            const auto start=i++;
            while(i<s.size()&&(letter(s[i])||s[i]=='\''))++i;
            wordPhones(s.substr(start,i-start),p);
            if(i<s.size()&&s[i]!='.'&&s[i]!='!'&&s[i]!='?'&&s[i]!=','&&s[i]!=';'&&s[i]!=':')p.add(Phone::pause);
        }
        else if(digit(s[i])){wordPhones(numbers[static_cast<std::size_t>(s[i]-'0')],p);p.add(Phone::pause);++i;}
        else
        {
            if(s[i]=='?'||s[i]=='.'||s[i]=='!')p.add(s[i]=='?'?Phone::question:Phone::rest);
            else if(s[i]==','||s[i]==';'||s[i]==':'||s[i]=='\n')p.add(Phone::rest);
            ++i;
        }
    }
    return p;
}

// One serialized writer (processor's existing state lock); audio reads a
// complete atomic packet without allocation, waiting or sharing mutable text.
struct Programs { Program text,phonetic; };
class Mailbox
{
public:
    void publish(const Programs& p) noexcept
    {
        revision.fetch_add(1,std::memory_order_seq_cst);
        write(0,p.text);write(1,p.phonetic);
        revision.fetch_add(1,std::memory_order_seq_cst);
    }
    bool isCurrent(unsigned seen) const noexcept { return revision.load(std::memory_order_acquire)==seen; }
    bool read(Programs& p,unsigned& seen) const noexcept
    {
        const auto begin=revision.load(std::memory_order_seq_cst);
        if(begin==seen||(begin&1u))return false;
        Programs candidate;
        load(0,candidate.text);load(1,candidate.phonetic);
        std::atomic_thread_fence(std::memory_order_seq_cst);
        if(revision.load(std::memory_order_seq_cst)!=begin)return false;
        p=candidate;seen=begin;return true;
    }
private:
    static_assert(std::atomic<unsigned>::is_always_lock_free,"Speech packets must be lock-free");
    std::atomic<unsigned> revision{0};
    std::array<std::atomic<unsigned>,2> sizes{};
    std::array<std::array<std::atomic<unsigned>,maxPhones>,2> packets{};
    void write(std::size_t slot,const Program& p) noexcept
    {
        const auto n=std::min(p.size,maxPhones);
        for(std::size_t i=0;i<n;++i)packets[slot][i].store(p.phones[i],std::memory_order_relaxed);
        sizes[slot].store(static_cast<unsigned>(n),std::memory_order_relaxed);
    }
    void load(std::size_t slot,Program& p) const noexcept
    {
        p.size=std::min<std::size_t>(sizes[slot].load(std::memory_order_relaxed),maxPhones);
        for(std::size_t i=0;i<p.size;++i)p.phones[i]=static_cast<std::uint16_t>(packets[slot][i].load(std::memory_order_relaxed));
    }
};

struct Articulation
{
    float ms,f1,f2,f3,voice,noise,amplitude;
    bool stop=false;
};
inline constexpr Articulation shape(Phone p) noexcept
{
    switch(p)
    {
        case Phone::aa: return {124,730,1100,2450,1,0,.95f};
        case Phone::ae: return {118,660,1720,2500,1,0,.95f};
        case Phone::ah: return {105,530,1300,2500,1,0,.85f};
        case Phone::ao: return {130,500,870,2500,1,0,.92f};
        case Phone::aw: return {160,720,1200,2500,1,0,.95f};
        case Phone::ay: return {160,710,1350,2500,1,0,.95f};
        case Phone::eh: return {105,550,1850,2500,1,0,.9f};
        case Phone::er: return {125,490,1370,1690,1,0,.84f};
        case Phone::ey: return {155,510,1950,2550,1,0,.91f};
        case Phone::ih: return {95,390,1960,2550,1,0,.85f};
        case Phone::iy: return {124,280,2250,2950,1,0,.82f};
        case Phone::ow: return {160,500,970,2550,1,0,.92f};
        case Phone::oy: return {170,490,900,2500,1,0,.94f};
        case Phone::uh: return {96,420,1020,2350,1,0,.78f};
        case Phone::uw: return {130,290,820,2230,1,0,.81f};
        case Phone::b: return {70,180,990,2100,.65f,.4f,.75f,true};
        case Phone::d: return {67,240,1800,2900,.6f,.75f,.7f,true};
        case Phone::g: return {77,250,1500,2200,.65f,.65f,.75f,true};
        case Phone::p: return {76,250,950,2100,0,.85f,.68f,true};
        case Phone::t: return {75,250,2300,3500,0,1,.7f,true};
        case Phone::k: return {87,250,1550,2700,0,1,.73f,true};
        case Phone::ch: return {112,300,1950,3150,0,1,.7f,true};
        case Phone::jh: return {105,300,1900,3100,.3f,.95f,.72f,true};
        case Phone::dh: return {73,360,1600,3000,.65f,.45f,.56f};
        case Phone::th: return {92,330,1600,3500,0,.75f,.45f};
        case Phone::f: return {90,350,1800,3400,0,.85f,.48f};
        case Phone::v: return {84,370,1550,3200,.64f,.5f,.54f};
        case Phone::h: return {64,550,1500,2600,0,.78f,.47f};
        case Phone::s: return {111,380,3500,4800,0,1,.63f};
        case Phone::z: return {102,380,3400,4600,.48f,.95f,.65f};
        case Phone::sh: return {119,400,2100,3100,0,1,.67f};
        case Phone::zh: return {108,400,2100,3100,.48f,.9f,.67f};
        case Phone::l: return {78,380,1300,2700,1,0,.62f};
        case Phone::m: return {81,285,1000,2100,1,0,.61f};
        case Phone::n: return {76,290,1700,2600,1,0,.59f};
        case Phone::ng: return {91,290,1350,2350,1,0,.59f};
        case Phone::r: return {87,370,1250,1700,1,0,.68f};
        case Phone::w: return {79,290,750,2400,1,0,.64f};
        case Phone::y: return {72,290,2170,2850,1,0,.65f};
        case Phone::rest:case Phone::question:return {175,500,1500,2500,0,0,0};
        default:return {23,500,1500,2500,0,0,0};
    }
}
// Only the frication/noise component of these phones is attenuated.
// Strongest on S/Z; preserve voice excitation and less strident consonants.
inline constexpr float sibilanceWeight(Phone phone) noexcept
{
    switch(phone)
    {
        case Phone::s:case Phone::z:return 1.f;
        case Phone::sh:case Phone::zh:return .60f;
        case Phone::ch:case Phone::jh:return .45f;
        default:return 0.f;
    }
}
inline constexpr float pi=3.14159265358979323846f;
// Stable topology-preserving state-variable band pass. Coefficients are
// updated at control rate, never from a message thread.
struct Resonator
{
    float g=.1f,k=.5f,s1=0,s2=0,a1=1,a2=0,a3=0;
    void configure(float hz,float bw,float sr) noexcept
    {
        hz=std::clamp(hz,80.f,sr*.42f);
        g=std::tan(pi*hz/sr);k=std::clamp(bw/hz,.04f,1.8f);
        a1=1.f/(1.f+g*(g+k));a2=g*a1;a3=g*a2;
    }
    float process(float x) noexcept
    {
        const float v3=x-s2,v1=a1*s1+a2*v3,v2=s2+a2*s1+a3*v3;
        s1=2.f*v1-s1;s2=2.f*v2-s2;
        return v1*k; // unit peak
    }
    void reset() noexcept{s1=s2=0;}
};

class Engine
{
public:
    void prepare(double sampleRate) noexcept
    {
        sr=static_cast<float>(std::clamp(sampleRate,8000.0,384000.0));
        smooth=std::exp(-1.f/(sr*.008f));
        roundVoiceCoeff=1.f-std::exp(-2.f*pi*1500.f/sr);
        sibilanceCoeff=1.f-std::exp(-1.f/(sr*.0025f));reset();
    }
    void reset() noexcept
    {
        active=false;playing=false;pending.store(false);stopRequested.store(false);meter.store(false);tail.store(0.f);
        pos=0;elapsed=phase=inflection=amp=lp=lastVoice=noiseLow=voiceLow=roundVoice=0;fade=0;
        lastRendered=previousRendered=0;restartFade=1;controlCountdown=0;notePitch=bend=0;velocity=1;
        sibilanceGain=1.f;
        for(auto& r:resonators)r.reset();
        for(std::size_t i=0;i<info.size();++i)values[i]=info[i].initial;
        targets=values;
    }
    void publish(const Programs& p,bool stop) noexcept
    {
        if(stop){pending.store(false,std::memory_order_release);stopRequested.store(true,std::memory_order_release);}
        mailbox.publish(p);
    }
    void requestSpeak() noexcept {pending.store(true,std::memory_order_release);}
    bool isPlaying() const noexcept{return meter.load(std::memory_order_relaxed);}
    float tailSeconds() const noexcept{return tail.load(std::memory_order_relaxed);}
    void disable() noexcept
    { active=false;playing=false;fade=0;lastRendered=0;pending.store(false);meter.store(false);tail.store(0.f);bend=0; }
    void setControls(bool enabled,const Controls& c,bool phonetic,bool sing) noexcept
    {
        if(stopRequested.exchange(false,std::memory_order_acq_rel))playing=false;
        mailbox.read(programs,seen);
        if(active&&!enabled){playing=false;pending.store(false);bend=0;}
        active=enabled;usePhonetic=phonetic;singing=sing;
        for(std::size_t i=0;i<count;++i)targets[i]=std::isfinite(c[i])?std::clamp(c[i],info[i].low,info[i].high):info[i].initial;
        if(pending.exchange(false,std::memory_order_acq_rel)&&active)
        {
            // The editor can publish immediately before triggering. If a
            // writer is still updating the packet, wait for the next block
            // instead of starting the previous phrase.
            mailbox.read(programs,seen);
            if(mailbox.isCurrent(seen))start(0,1);
            else pending.store(true,std::memory_order_release);
        }
        meter.store(playing,std::memory_order_relaxed);
        const auto n=std::max((usePhonetic?programs.phonetic:programs.text).size,playing?utterance.size:std::size_t{0});
        tail.store(active?static_cast<float>(n)*.23f/(targets[speed]*.01f):0.f,std::memory_order_relaxed);
    }
    void midiEvent(const std::uint8_t* data,int bytes) noexcept
    {
        if(!active||!data||bytes<3)return;
        const unsigned type=data[0]&0xf0u;
        if(type==0x90u&&data[2]>0)start(static_cast<float>(static_cast<int>(data[1]&127u)-60),static_cast<float>(data[2]&127u)/127.f);
        else if(type==0xe0u)bend=2.f*static_cast<float>((static_cast<int>(data[2]&127u)<<7)+static_cast<int>(data[1]&127u)-8192)/8192.f;
        else if(type==0xb0u&&(data[1]==120||data[1]==123)){playing=false;bend=0;meter.store(false,std::memory_order_relaxed);}
    }
    void process(float& l,float& r) noexcept
    {
        if(!active&&fade==0)return;
        // Bypass fade leaves all other serial modules and fixed latency alone.
        fade=std::clamp(fade+(active?1.f:-1.f)/(sr*.006f),0.f,1.f);
        for(std::size_t i=0;i<count;++i)values[i]=targets[i]+smooth*(values[i]-targets[i]);
        float sample=0;
        if(playing)
        {
            sample=tickVoice();
            if(pos>=utterance.size){playing=false;meter.store(false,std::memory_order_relaxed);}
        }
        // The last speech sample decays on stop/end and restart crossfades
        // avoid clicks from repeated note or sequencer triggers.
        else sample=std::abs(lastRendered)>1.e-8f?lastRendered*smooth:0.f;
        if(restartFade<1.f)
        {
            restartFade=std::min(1.f,restartFade+1.f/(sr*.004f));
            sample=previousRendered+(sample-previousRendered)*restartFade;
        }
        lastRendered=sample;
        const float voice=sample*std::exp(values[level]*.11512925465f);
        // SPEAK is a generator. Match the former fully-wet setting while
        // enabled, preserving the short bypass crossfade and global MIX.
        l=l*(1.f-fade)+voice*fade;r=r*(1.f-fade)+voice*fade;
    }
private:
    Mailbox mailbox;
    Programs programs;
    Program utterance;
    unsigned seen=0;
    std::atomic<bool> pending{false},stopRequested{false},meter{false};
    std::atomic<float> tail{0.f};
    bool active=false,playing=false,usePhonetic=false,singing=false;
    std::size_t pos=0;
    float sr=48000,smooth=.995f,fade=0,elapsed=0,phase=0,inflection=0,amp=0,lp=0,
        lastVoice=0,noiseLow=0,voiceLow=0,notePitch=0,bend=0,velocity=1,lastRendered=0,previousRendered=0,restartFade=1;
    float f1=500,f2=1500,f3=2500,lpCoeff=.5f,roundVoice=0,roundVoiceCoeff=.18f;
    float sibilanceGain=1.f,sibilanceCoeff=.008f;
    std::uint32_t rng=0x823acde1u;
    int controlCountdown=0;
    Controls targets{},values{};
    std::array<Resonator,3> resonators{};
    void start(float note,float vel) noexcept
    {
        // The fixed-size complete packet cached at the block boundary is
        // copied once for this utterance; text edits do not tear active speech.
        utterance=usePhonetic?programs.phonetic:programs.text;
        if(utterance.size==0){playing=false;meter.store(false);return;}
        previousRendered=lastRendered;restartFade=0;
        pos=0;elapsed=0;inflection=0;notePitch=note;velocity=std::clamp(vel,.04f,1.f);
        playing=true;controlCountdown=0;meter.store(true,std::memory_order_relaxed);
    }
    float noise() noexcept
    {
        rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;
        return static_cast<float>(rng>>8)*(2.f/16777215.f)-1.f;
    }
    static Articulation articulate(Phone ph,float p) noexcept
    {
        auto a=shape(ph);float t=std::clamp((p-.25f)*1.5f,0.f,1.f);
        const auto glide=[&](Phone dest){const auto d=shape(dest);a.f1+=(d.f1-a.f1)*t;a.f2+=(d.f2-a.f2)*t;a.f3+=(d.f3-a.f3)*t;};
        if(ph==Phone::ay||ph==Phone::ey||ph==Phone::oy)glide(Phone::iy);
        if(ph==Phone::aw||ph==Phone::ow)glide(Phone::uw);
        return a;
    }
    float tickVoice() noexcept
    {
        if(pos>=utterance.size)return 0;
        auto token=utterance.phones[pos];auto phone=phoneOf(token);
        if(static_cast<unsigned>(phone)>=static_cast<unsigned>(Phone::count)){++pos;elapsed=0;return 0;}
        auto a=shape(phone);
        const float stress=stressOf(token)>0?std::min(1.f,static_cast<float>(stressOf(token))*.4f+.6f):0.f;
        const float express=values[expression]*.01f;
        // Keep the old 45% default, but offer roughly triple the old maximum
        // pitch movement. Timing/dynamics increase more gently to keep words clear.
        const float excess=std::max(0.f,(express-.45f)/.55f);
        const float contour=express+2.f*excess;
        const float emphasis=express+.55f*excess;
        const float robotValue=values[robot]*.02f-1.f;
        const float natural=std::max(0.f,-robotValue),mechanical=std::max(0.f,robotValue);
        const float character=values[voiceCharacter]*.01f;
        const float mouthAmount=values[mouth]*.01f;
        const float mouthOpen=std::max(0.f,mouthAmount),mouthClosed=std::max(0.f,-mouthAmount);
        const float length=a.ms*.001f*(1.f+stress*.25f*emphasis);
        elapsed+=values[speed]*.01f/sr;
        if(elapsed>=length)
        {
            elapsed=std::max(0.f,elapsed-length);++pos;
            if(pos>=utterance.size)return lastRendered*smooth;
            token=utterance.phones[pos];phone=phoneOf(token);a=shape(phone);controlCountdown=0;
        }
        const float progress=std::clamp(elapsed/std::max(.001f,a.ms*.001f),0.f,1.f);
        a=articulate(phone,progress);
        auto next=a;
        if(pos+1<utterance.size)next=shape(phoneOf(utterance.phones[pos+1]));
        // At the softer end, overlap phonemes more; the machine voice has
        // shorter and more distinct articulation. All transitions stay smoothed.
        const float blend=std::clamp((progress-(.70f-.13f*natural+.08f*mechanical))*(2.f+.3f*natural),
                                     0.f,.6f+.12f*natural-.25f*mechanical);
        // VOICE scales the vocal tract globally, MOUTH now has a much wider
        // upper-formant range and some influence on the first formant.
        const float lowScale=std::exp2(values[throat]*.005f+.35f*mouthAmount+.20f*character);
        const float highScale=std::exp2(values[mouth]*.009f+.34f*character);
        const float targetF1=(a.f1+(next.f1-a.f1)*blend)*lowScale;
        const float targetF2=std::max(targetF1*1.13f,(a.f2+(next.f2-a.f2)*blend)*highScale);
        const float targetF3=std::max(targetF2*1.08f,(a.f3+(next.f3-a.f3)*blend)*highScale*std::sqrt(lowScale));
        const float motion=1.f-smooth;
        f1+=motion*(targetF1-f1);f2+=motion*(targetF2-f2);f3+=motion*(targetF3-f3);
        if(--controlCountdown<=0)
        {
            controlCountdown=16;
            const float bandwidth=1.f+.25f*natural-.35f*mechanical;
            resonators[0].configure(f1,110.f*bandwidth,sr);
            resonators[1].configure(f2,150.f*bandwidth,sr);
            resonators[2].configure(f3,240.f*bandwidth,sr);
            lpCoeff=1.f-std::exp(-2.f*pi*std::min(values[highCut],sr*.43f)/sr);
        }
        inflection+=1.f/sr;
        float pitchVariation=singing?contour*.35f*std::sin(2.f*pi*5.f*inflection)
            :contour*(1.45f*stress+.8f*std::sin(2.f*pi*2.6f*inflection)-1.1f*progress);
        if(!singing&&pos+1<utterance.size&&phoneOf(utterance.phones[pos+1])==Phone::question)
            pitchVariation+=contour*3.f*progress;
        // The robot control shapes oscillator regularity without quantising
        // the actual MIDI/PITCH/bend value. Keep some EXPR range at maximum.
        pitchVariation*=1.f+.35f*natural-.80f*mechanical;
        if(natural>0.f&&!singing)
            pitchVariation+=natural*(.18f*std::sin(2.f*pi*1.37f*inflection)+.10f*std::sin(2.f*pi*7.1f*inflection));
        const float voicePitch=singing?0.f:character*(character<0.f?4.5f:7.5f);
        const float base=singing?261.6256f:132.f;
        const float hz=std::clamp(base*std::exp2((notePitch+bend+values[pitch]+pitchVariation+voicePitch)/12.f),38.f,std::min(2300.f,sr*.15f));
        const float inc=hz/sr;
        // Band-limited saw excitation, one-pole glottal tilt. Preserves
        // harmonics for formants without harsh discontinuities at high notes.
        phase+=inc;if(phase>=1.f)phase-=1.f;
        const auto blep=[inc](float t)
        {
            if(t<inc){t/=inc;return t+t-t*t-1.f;}
            if(t>1.f-inc){t=(t-1.f)/inc;return t*t+t+t+1.f;}
            return 0.f;
        };
        float glottal=2.f*phase-1.f-blep(phase);
        if(mechanical>0.f)
        {
            // A band-limited pulse gives a more distinctly robotic oscillator,
            // without introducing the hard edges of an aliased square wave.
            constexpr float duty=.32f;
            const float fallingPhase=phase>=duty?phase-duty:phase+1.f-duty;
            const float pulse=(phase<duty?1.f:-1.f)+blep(phase)-blep(fallingPhase)+1.f-2.f*duty;
            glottal+=.72f*mechanical*(.72f*pulse-glottal);
        }
        voiceLow+=.20f*(glottal-voiceLow);
        roundVoice+=roundVoiceCoeff*(voiceLow-roundVoice);
        const float voiceSource=voiceLow+.48f*natural*(roundVoice-voiceLow);
        const float air=noise();noiseLow+=.15f*(air-noiseLow);const float hiss=air-noiseLow;
        float voiced=a.voice,unvoiced=a.noise;
        float envelope=std::min(1.f,progress*8.f)*std::min(1.f,(1.f-progress)*7.f);
        if(a.stop)
        {
            const float burst=std::clamp(1.f-std::abs(progress-.67f)*5.5f,0.f,1.f);
            voiced*=progress<.50f?.16f:.70f;unvoiced*=burst;
            envelope*=.25f+.75f*burst;
        }
        else if(isVowel(phone))envelope=.65f+.35f*envelope;
        // Attenuate consonant noise before it reaches the vocal resonators,
        // and also the direct hiss below. The same short sample-rate-aware
        // smoothing prevents abrupt gain changes on phone transitions.
        const float attenuation=values[sibilance]*.01f*sibilanceWeight(phone);
        const float desiredSibilance=attenuation>0.f?std::exp(-3.453877639f*attenuation):1.f; // up to -30 dB at source
        sibilanceGain+=sibilanceCoeff*(desiredSibilance-sibilanceGain);
        unvoiced*=sibilanceGain;
        const float aspiration=(values[breath]*.0035f+.065f*natural)*voiced*sibilanceGain;
        const float excitation=voiceSource*voiced+(unvoiced*.7f+aspiration)*hiss;
        const float r1=resonators[0].process(excitation),r2=resonators[1].process(excitation),r3=resonators[2].process(excitation);
        // Formant frequency shifts alone can be masked by the dominant first
        // formant. A more open mouth favours the upper formants and a brighter
        // glottal component; a more closed mouth emphasises the lower ones.
        const float mouthPresence=1.f+1.75f*mouthOpen-.65f*mouthClosed;
        const float mouthBody=1.f-.55f*mouthOpen+.18f*mouthClosed;
        const float direct=.07f+.12f*mechanical-.025f*mouthOpen-.045f*mouthClosed;
        const float brightVoice=.50f*mouthOpen*(glottal-voiceLow)*voiced;
        const float filtered=(mouthBody*r1+.80f*r2*mouthPresence+.48f*r3*mouthPresence)
            +.18f*hiss*unvoiced+direct*voiceSource*voiced+brightVoice;
        const float ampTarget=a.amplitude*envelope*(.8f+.2f*stress*emphasis);
        amp+=motion*(ampTarget-amp);
        const float excitationLevel=filtered*amp*4.8f*(1.f+.55f*mouthOpen);
        const float signal=.9f*excitationLevel/(1.f+std::abs(excitationLevel));
        lp+=lpCoeff*(signal-lp);
        lastVoice=lp;
        return std::clamp(lastVoice*velocity,-1.f,1.f);
    }
};
}

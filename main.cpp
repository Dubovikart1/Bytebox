// ============================================================
//  Bytebox  (by babelbo)
//  by babelbo
// ============================================================

#include <bits/stdc++.h>
#include <filesystem>

using namespace std;
namespace fs = filesystem;
using ll = long long;

vector<vector<string>> db;
vector<string> args;
string dbname = "database.db";

// by babelbo :: value codec
namespace codec
{
    bool needsquote(const string& s){
        if(s.empty()) return true;
        for(char c : s){
            if(c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == '"' || c == '\\') return true;
        }
        return false;
    }

    string encode(const string& s){
        if(!needsquote(s)) return s;
        string out = "\"";
        for(char c : s){
            if(c == '\\') out += "\\\\";
            else if(c == '"') out += "\\\"";
            else if(c == '\n') out += "\\n";
            else if(c == '\t') out += "\\t";
            else if(c == '\r') out += "\\r";
            else out += c;
        }
        out += "\"";
        return out;
    }

    bool decode(const string& tok, string& out){
        out.clear();
        if(tok.size() >= 2 && tok.front() == '"' && tok.back() == '"'){
            for(size_t i = 1; i + 1 < tok.size(); i++){
                if(tok[i] == '\\'){
                    if(i + 1 >= tok.size() - 1){
                        out += '\\';
                        continue;
                    }
                    char n = tok[i + 1];
                    if(n == '\\' || n == '"'){ out += n; i++; }
                    else if(n == 'n'){ out += '\n'; i++; }
                    else if(n == 't'){ out += '\t'; i++; }
                    else if(n == 'r'){ out += '\r'; i++; }
                    else { out += n; i++; }
                } else {
                    out += tok[i];
                }
            }
            return true;
        }
        if(tok == "\"\"" || tok == "''"){ out = ""; return true; }
        out = tok;
        return true;
    }

    vector<string> split(const string& line){
        vector<string> out;
        string cur;
        bool inq = false;
        bool esc = false;
        bool has = false;
        for(size_t i = 0; i < line.size(); i++){
            char c = line[i];
            if(inq){
                cur += c;
                has = true;
                if(esc){
                    esc = false;
                } else if(c == '\\'){
                    esc = true;
                } else if(c == '"'){
                    inq = false;
                }
                continue;
            }
            if(c == ' ' || c == '\t' || c == '\r' || c == '\n'){
                if(has){
                    string v;
                    decode(cur, v);
                    out.push_back(v);
                    cur.clear();
                    has = false;
                }
            } else if(c == '"' && !has){
                inq = true;
                has = true;
                cur += c;
            } else {
                cur += c;
                has = true;
            }
        }
        if(has){
            string v;
            decode(cur, v);
            out.push_back(v);
        }
        return out;
    }
}

// Babelbo :: storage
namespace f{
    bool endswith(const string& s, const string& suf){
        return s.size() >= suf.size() && s.compare(s.size()-suf.size(), suf.size(), suf) == 0;
    }

    // by babelbo :: JSON table support
    namespace json
    {
        void skipws(const string& s, size_t& i){
            while(i < s.size() && (s[i]==' '||s[i]=='\t'||s[i]=='\r'||s[i]=='\n')) i++;
        }
        bool parseString(const string& s, size_t& i, string& out){
            if(i >= s.size() || s[i] != '"') return false;
            i++;
            out.clear();
            while(i < s.size()){
                char c = s[i++];
                if(c == '"') return true;
                if(c == '\\'){
                    if(i >= s.size()) return false;
                    char n = s[i++];
                    if(n=='"'||n=='\\'||n=='/') out += n;
                    else if(n=='n') out += '\n';
                    else if(n=='t') out += '\t';
                    else if(n=='r') out += '\r';
                    else if(n=='b') out += '\b';
                    else if(n=='f') out += '\f';
                    else if(n=='u'){
                        // skip unicode escape, keep as-is
                        if(i+4 > s.size()) return false;
                        out += "\\u";
                        out.append(s, i, 4);
                        i += 4;
                    } else out += n;
                } else {
                    out += c;
                }
            }
            return false;
        }
        bool parseValue(const string& s, size_t& i, string& out){
            skipws(s,i);
            if(i >= s.size()) return false;
            if(s[i] == '"') return parseString(s,i,out);
            if(s[i]=='{'||s[i]=='['){
                // store raw for nested, but we don't expect nested in table; capture raw
                char open=s[i], close=(s[i]=='{'?'}':']');
                int depth=0; size_t start=i;
                bool inq=false, esc=false;
                while(i<s.size()){
                    char c=s[i++];
                    if(inq){ if(esc) esc=false; else if(c=='\\') esc=true; else if(c=='"') inq=false; continue; }
                    if(c=='"'){ inq=true; continue; }
                    if(c==open) depth++;
                    else if(c==close){ depth--; if(depth==0) break; }
                }
                out = s.substr(start, i-start);
                return true;
            }
                        // literal: number, true, false, null
            size_t start=i;
            while(i<s.size() && string(" \t\r\n,]}").find(s[i])==string::npos) i++;
            if(i==start) return false;
            out = s.substr(start, i-start);
            return true;
        }
                string esc(const string& in){
            string out="\"";
            for(unsigned char c: in){
                if(c=='"') out+="\\\"";
                else if(c=='\\') out+="\\\\";
                else if(c=='\n') out+="\\n";
                else if(c=='\t') out+="\\t";
                else if(c=='\r') out+="\\r";
                else if(c < 0x20){ char buf[8]; snprintf(buf,sizeof(buf),"\\u%04x",c); out+=buf; }
                else out+= (char)c;
            }
            out+="\"";
            return out;
        }
        bool isNumber(const string& s){
            if(s.empty()) return false;
            try{ size_t p=0; stod(s,&p); return p==s.size(); }
            catch(...){ return false; }
        }
        bool isLiteral(const string& s){
            return s=="true"||s=="false"||s=="null"||isNumber(s);
        }
        string dumpValue(const string& v){
            // keep typed literals as-is
            if(isLiteral(v)) return v;
            return esc(v);
        }

        bool parseObject(const string& s, size_t& i, map<string,string>& obj, vector<string>& order){
            if(i>=s.size()||s[i]!='{') return false;
            i++;
            skipws(s,i);
            if(i<s.size() && s[i]=='}'){ i++; return true; }
            while(i<s.size()){
                skipws(s,i);
                string k; if(!parseString(s,i,k)) return false;
                skipws(s,i);
                if(i>=s.size()||s[i]!=':') return false;
                i++;
                string v; if(!parseValue(s,i,v)) return false;
                if(!obj.count(k)) order.push_back(k);
                obj[k]=v;
                skipws(s,i);
                if(i<s.size() && s[i]==','){ i++; continue; }
                if(i<s.size() && s[i]=='}'){ i++; break; }
                return false;
            }
            return true;
        }

        bool load(const string& path, vector<vector<string>>& outdb){
            ifstream in(path);
            if(!in.is_open()) return true; // missing file -> empty
            string s((istreambuf_iterator<char>(in)), istreambuf_iterator<char>());
            in.close();
            size_t i=0; skipws(s,i);
            if(i>=s.size()) { outdb.clear(); return true; }

            auto loadArrayOfObjects = [&](size_t& j, const vector<string>* presetHeader, vector<vector<string>>& dst)->bool{
                if(j>=s.size()||s[j]!='[') return false;
                j++;
                skipws(s,j);
                if(j<s.size() && s[j]==']'){ j++; return true; }
                vector<string> header = presetHeader ? *presetHeader : vector<string>{};
                bool headerFixed = presetHeader != nullptr;
                vector<map<string,string>> objs;
                vector<vector<string>> orders;
                while(j<s.size()){
                    skipws(s,j);
                    map<string,string> obj; vector<string> order;
                    if(!parseObject(s,j,obj,order)) return false;
                    objs.push_back(obj); orders.push_back(order);
                    if(!headerFixed){
                        for(auto &k: order){
                            bool found=false; for(auto &h: header) if(h==k){found=true;break;}
                            if(!found) header.push_back(k);
                        }
                    }
                    skipws(s,j);
                    if(j<s.size() && s[j]==','){ j++; continue; }
                    if(j<s.size() && s[j]==']'){ j++; break; }
                    return false;
                }
                if(dst.empty()) dst.push_back(header);
                else dst[0]=header;
                // if header was preset, also include any new keys from rows? (keep preset order, append unknowns)
                if(headerFixed){
                    for(auto &ord: orders){
                        for(auto &k: ord){
                            bool found=false; for(auto &h: dst[0]) if(h==k){found=true;break;}
                            if(!found) dst[0].push_back(k);
                        }
                    }
                }
                for(size_t r=0;r<objs.size();r++){
                    vector<string> row(dst[0].size(), "");
                    for(auto &kv : objs[r]){
                        for(size_t c=0;c<dst[0].size();c++) if(dst[0][c]==kv.first){ row[c]=kv.second; break; }
                    }
                    dst.push_back(row);
                }
                return true;
            };

            if(s[i] == '{'){
                // by babelbo :: envelope format { "columns": [...], "rows": [ {...}, ... ] }
                i++;
                vector<string> header;
                bool hasHeader=false;
                vector<vector<string>> rowsTmp;
                bool hasRows=false;
                skipws(s,i);
                if(i<s.size() && s[i]=='}'){ outdb.clear(); return true; }
                while(i<s.size()){
                    skipws(s,i);
                    string k; if(!parseString(s,i,k)) return false;
                    skipws(s,i); if(i>=s.size()||s[i]!=':') return false; i++; skipws(s,i);
                    if(k=="columns"){
                        if(i>=s.size()||s[i]!='[') return false; i++;
                        header.clear();
                        skipws(s,i);
                        if(i<s.size() && s[i]==']'){ i++; }
                        else {
                            while(i<s.size()){
                                string v; if(!parseValue(s,i,v)) return false; header.push_back(v);
                                skipws(s,i);
                                if(i<s.size() && s[i]==','){ i++; continue; }
                                if(i<s.size() && s[i]==']'){ i++; break; }
                                return false;
                            }
                        }
                        hasHeader=true;
                    } else if(k=="rows"){
                        // parse rows later-aware; use preset header if known
                        vector<vector<string>> tmp;
                        const vector<string>* preset = hasHeader ? &header : nullptr;
                        size_t j=i;
                        if(!loadArrayOfObjects(j, preset, tmp)) return false;
                        rowsTmp = tmp;
                        hasRows=true;
                        i=j;
                    } else {
                        string dummy; if(!parseValue(s,i,dummy)) return false;
                    }
                    skipws(s,i);
                    if(i<s.size() && s[i]==','){ i++; continue; }
                    if(i<s.size() && s[i]=='}'){ i++; break; }
                    return false;
                }
                outdb.clear();
                if(hasHeader){
                    outdb.push_back(header);
                    if(hasRows){
                        // rowsTmp has header at [0]
                        // align rowsTmp rows to header
                        vector<string> rowHeader = rowsTmp.empty()? vector<string>{} : rowsTmp[0];
                        for(size_t r=1;r<rowsTmp.size();r++){
                            vector<string> row(header.size(), "");
                            for(size_t c=0;c<header.size();c++){
                                // find in rowHeader
                                for(size_t rc=0; rc<rowHeader.size() && rc<rowsTmp[r].size(); rc++){
                                    if(rowHeader[rc]==header[c]){ row[c]=rowsTmp[r][rc]; break; }
                                }
                            }
                            // also append unknown keys from rowHeader not in header
                            for(size_t rc=0; rc<rowHeader.size(); rc++){
                                bool found=false; for(auto &h: outdb[0]) if(h==rowHeader[rc]){found=true;break;}
                                if(!found){
                                    outdb[0].push_back(rowHeader[rc]);
                                    for(size_t rr=1; rr<outdb.size(); rr++) outdb[rr].push_back("");
                                    row.push_back(rc < rowsTmp[r].size() ? rowsTmp[r][rc] : "");
                                }
                            }
                            // row may be shorter if we appended; rebuild to match outdb[0]
                            if(row.size() != outdb[0].size()){
                                vector<string> fixed(outdb[0].size(), "");
                                for(size_t c=0;c<outdb[0].size();c++){
                                    for(size_t rc=0; rc<rowHeader.size() && rc<rowsTmp[r].size(); rc++){
                                        if(rowHeader[rc]==outdb[0][c]){ fixed[c]=rowsTmp[r][rc]; break; }
                                    }
                                }
                                row = fixed;
                            }
                            outdb.push_back(row);
                        }
                    }
                } else if(hasRows){
                    outdb = rowsTmp;
                }
                return true;
            }

            if(s[i] != '[') return false;
            size_t j=i; j++; skipws(s,j);
            if(j>=s.size()) return false;
            if(s[j]==']'){ outdb.clear(); return true; }
            if(s[j]=='['){
                i++; // consume '['
                while(i<s.size()){
                    skipws(s,i);
                    if(i>=s.size()||s[i]!= '[') return false;
                    i++;
                    vector<string> row;
                    skipws(s,i);
                    if(i<s.size() && s[i]==']'){ i++; }
                    else {
                        while(i<s.size()){
                            string v; if(!parseValue(s,i,v)) return false;
                            row.push_back(v);
                            skipws(s,i);
                            if(i<s.size() && s[i]==','){ i++; continue; }
                            if(i<s.size() && s[i]==']'){ i++; break; }
                            return false;
                        }
                    }
                    outdb.push_back(row);
                    skipws(s,i);
                    if(i<s.size() && s[i]==','){ i++; continue; }
                    if(i<s.size() && s[i]==']'){ i++; break; }
                    return false;
                }
                return true;
            }
            if(s[j]=='{'){
                return loadArrayOfObjects(i, nullptr, outdb);
            }
            return false;
        }

        bool save(const string& path, const vector<vector<string>>& db){
            string tmp = path + ".tmp";
            ofstream out(tmp);
            if(!out.is_open()) return false;
            if(db.empty()){
                out << "[]\n";
            } else {
                const auto& header = db[0];
                // by babelbo :: envelope preserves header when there are no data rows
                out << "{\n";
                out << "  \"columns\": [";
                for(size_t c=0;c<header.size();c++){
                    if(c) out << ", ";
                    out << esc(header[c]);
                }
                out << "],\n";
                out << "  \"rows\": [\n";
                for(size_t r=1;r<db.size();r++){
                    out << "    {";
                    for(size_t c=0;c<header.size();c++){
                        if(c) out << ", ";
                        out << esc(header[c]) << ": ";
                        string v = (c < db[r].size() ? db[r][c] : "");
                        out << dumpValue(v);
                    }
                    out << "}";
                    if(r+1<db.size()) out << ",";
                    out << "\n";
                }
                out << "  ]\n";
                out << "}\n";
            }
            out.close();
            if(!out) return false;
            error_code ec; fs::rename(tmp, path, ec);
            return !ec;
        }
    }

    bool isjson(){
        return endswith(dbname, ".json");
    }

    void init(){
        ifstream dbnf("config/dbname");
        if(dbnf.is_open()){
            string buf;
            if(getline(dbnf, buf) && !buf.empty()){
                dbname = buf;
            }
        }
        dbnf.close();
        db.clear();
        if(isjson()){
            json::load(dbname, db);
            return;
        }
        ifstream initf(dbname);
        string buf;
        if(initf.is_open()){
            while(getline(initf, buf)){
                if(!buf.empty() && buf.back()=='\r') buf.pop_back();
                db.push_back(codec::split(buf));
            }
        }
        initf.close();
    }

    void write(){
        if(isjson()){
            if(!json::save(dbname, db)){
                cerr << "Error: write failed\n";
            }
            return;
        }
        string tmp = dbname + ".tmp";
        ofstream outf(tmp);
        if(!outf.is_open()){
            cerr << "Error: cannot open database\n";
            return;
        }
        for(int i = 0; i < (int)db.size(); i++){
            for(int j = 0; j < (int)db[i].size(); j++){
                if(j) outf << ' ';
                outf << codec::encode(db[i][j]);
            }
            outf << "\n";
        }
        outf.close();
        if(!outf){
            cerr << "Error: write failed\n";
            return;
        }
        error_code ec;
        fs::rename(tmp, dbname, ec);
        if(ec){
            cerr << "Error: rename failed\n";
        }
    }
}

bool interpretator(string cmd);

// Babelbo :: interpreter
namespace it
{
    namespace view
    {
        void printrows(const vector<int>& rows, bool alwaysheader);
    }

    void help(){
        ifstream helpfile("config/help.txt");
        if(helpfile.is_open()){
            string buf;
            while(getline(helpfile, buf)){
                cout << buf << "\n";
            }
        } else {
            // by babelbo
            cout << "Bytebox (by babelbo) - run with config/help.txt present for full help\n";
        }
        helpfile.close();
    }

    namespace dbv
    {
        bool setdb(string path){
            if(path.empty()) return false;
            ofstream cf("config/dbname");
            if(!cf.is_open()) return false;
            cf << path << "\n";
            cf.close();
            if(!cf) return false;
            return true;
        }
    }

    void read() {
        vector<int> rows;
        for (int i = 1; i < (int)db.size(); i++) {
            rows.push_back(i);
        }
        view::printrows(rows, true);
    }

    namespace add
    {
        void dbadd(vector<string> arg){
            vector<string> buf;
            for(int i = 1; i < (int)arg.size(); i++){
                buf.push_back(arg[i]);
            }
            if(db.empty()){
                // by babelbo :: first row becomes the header (matches documented behavior)
                db.push_back(buf);
                return;
            }
            db.push_back(buf);
        }
        void addcol(string a){
            if (db.empty()) {
                db.push_back({});
            }
            db[0].push_back(a);
        }
    } 
    namespace get
    {
        void getcol(int id){
            for(int i = 1; i < db.size(); i++){
                if (id >= 0 && id < (int)db[i].size()) {
                    cout << db[i][id] << "\n";
                }
            }
        }

        void getrow(int id){
            if (id >= 0 && id < db.size()) {
                for(int i = 0; i < db[id].size(); i++){
                    cout << db[id][i] << "\n";
                }
            }
        }

        void dbget(int x, int y){
            if (x >= 0 && x < db.size() && y >= 0 && y < db[x].size()) {
                cout << db[x][y] << "\n";
            }
        }
    } 
    
    namespace setv
    {
        bool setvalue(int x, int y, string val){
            if (x > 0 && x < (int)db.size() && y >= 0 && y < (int)db[x].size()) {
                db[x][y] = val;
                return true;
            }
            return false;
        }

        bool setrow(int x, vector<string> vals){
            if (x >= 0 && x < (int)db.size() && vals.size() == db[x].size()) {
                for(int j = 0; j < (int)vals.size(); j++){
                    db[x][j] = vals[j];
                }
                return true;
            }
            return false;
        }

        bool setcol(int y, vector<string> vals){
            if (y < 0) return false;
            int cnt = 0;
            for(int i = 1; i < db.size(); i++){
                if (y < (int)db[i].size()) {
                    cnt++;
                }
            }
            if (cnt == 0 || (int)vals.size() != cnt) return false;
            int k = 0;
            for(int i = 1; i < db.size(); i++){
                if (y < (int)db[i].size()) {
                    db[i][y] = vals[k];
                    k++;
                }
            }
            return true;
        }
    } 
    
    namespace sortv
    {
        // by babelbo :: numeric types (int/float)
        bool toint64(const string& s, long long &x){
            try{
                size_t p = 0;
                x = stoll(s, &p);
                return p == s.size();
            } catch(...){
                return false;
            }
        }

        bool tonum(const string& s, double &x){
            if(s.empty()) return false;
            // reject strings like "nan" "inf" that stod accepts
            char c = s[0];
            if(!(c=='-'||c=='+'||c=='.'||(c>='0'&&c<='9'))) return false;
            try{
                size_t p = 0;
                x = stod(s, &p);
                return p == s.size();
            } catch(...){
                return false;
            }
        }

        bool isbool(const string& s){
            return s=="true"||s=="false";
        }
        bool tobool(const string& s, int& v){
            if(s=="true"){ v=1; return true; }
            if(s=="false"){ v=0; return true; }
            return false;
        }

        string lower(string s){
            for(int i = 0; i < (int)s.size(); i++){
                if(s[i] >= 'A' && s[i] <= 'Z'){
                    s[i] = s[i] - 'A' + 'a';
                }
            }
            return s;
        }

        int cmp(string a, string b, bool num, bool ci){
            if(num){
                double x, y;
                bool ok1 = tonum(a, x);
                bool ok2 = tonum(b, y);
                if(ok1 && ok2){
                    if(x < y) return -1;
                    if(x > y) return 1;
                    return 0;
                }
                // numeric bools? treat true/false as 1/0
                int bx, by; bool bb1=tobool(a,bx), bb2=tobool(b,by);
                if(bb1 && bb2){ if(bx<by) return -1; if(bx>by) return 1; return 0; }
                if(ok1 != ok2){
                    return ok1 ? -1 : 1;
                }
                if(bb1 != bb2){
                    return bb1 ? -1 : 1;
                }
            }
            if(ci){
                a = lower(a);
                b = lower(b);
            }
            if(a < b) return -1;
            if(a > b) return 1;
            return 0;
        }

        bool emptyc(const vector<string> &r, int c){
            return c >= (int)r.size() || r[c].empty();
        }

        int cmpkey(const vector<string> &a, const vector<string> &b, const vector<int> &cols, bool desc, bool num, bool ci){
            for(int i = 0; i < (int)cols.size(); i++){
                int c = cols[i];
                bool ea = emptyc(a, c);
                bool eb = emptyc(b, c);
                if(ea && eb) continue;
                if(ea) return 1;
                if(eb) return -1;
                int r = cmp(a[c], b[c], num, ci);
                if(r != 0){
                    return desc ? -r : r;
                }
            }
            return 0;
        }

    } 

    int maxwidth(){
        int w = 0;
        for(int i = 0; i < (int)db.size(); i++){
            w = max(w, (int)db[i].size());
        }
        return w;
    }

    bool resolvecol(const string& tok, int& col, string& err){
        if(tok == "ALL"){
            col = -1;
            return true;
        }
        long long x;
        if(sortv::toint64(tok, x)){
            int w = maxwidth();
            if(x < 0 || x >= w){
                err = "column out of range";
                return false;
            }
            col = (int)x;
            return true;
        }
        if(db.empty() || db[0].empty()){
            err = "unknown column: " + tok;
            return false;
        }
        int found = -1;
        for(int i = 0; i < (int)db[0].size(); i++){
            if(db[0][i] == tok){
                if(found >= 0){
                    err = "duplicate column name: " + tok;
                    return false;
                }
                found = i;
            }
        }
        if(found < 0){
            err = "unknown column: " + tok;
            return false;
        }
        col = found;
        return true;
    }

    namespace sortv {
        bool sortrows(string col, bool desc, bool num, bool ci){
            if(db.size() < 2) return true;
            int w = 0;
            for(int i = 0; i < (int)db.size(); i++){
                w = max(w, (int)db[i].size());
            }
            vector<int> cols;
            if(col == "ALL"){
                for(int j = 0; j < w; j++){
                    cols.push_back(j);
                }
            } else {
                int c; string err;
                if(!resolvecol(col, c, err) || c < 0) return false;
                cols.push_back(c);
            }
            stable_sort(db.begin() + 1, db.end(), [&](const vector<string> &a, const vector<string> &b){
                return cmpkey(a, b, cols, desc, num, ci) < 0;
            });
            return true;
        }
    }

    namespace view
    {
        void printrows(const vector<int>& rows, bool alwaysheader){
            if(db.empty()) return;
            if(rows.empty() && !alwaysheader) return;
            int maxid = 0;
            for(int i = 0; i < (int)rows.size(); i++){
                maxid = max(maxid, rows[i]);
            }
            int wx = max(1, (int)to_string(maxid).size());
            int mc = (int)db[0].size();
            for(int i = 0; i < (int)rows.size(); i++){
                mc = max(mc, (int)db[rows[i]].size());
            }
            vector<int> cw(mc, 0);
            for(int j = 0; j < (int)db[0].size(); j++){
                cw[j] = max(cw[j], (int)db[0][j].size());
            }
            for(int i = 0; i < (int)rows.size(); i++){
                for(int j = 0; j < (int)db[rows[i]].size(); j++){
                    cw[j] = max(cw[j], (int)db[rows[i]][j].size());
                }
            }
            cout << left << setw(wx + 2) << "ID";
            for(int j = 0; j < (int)db[0].size(); j++){
                cout << left << setw(cw[j] + 2) << db[0][j];
            }
            cout << "\n";
            for(int i = 0; i < (int)rows.size(); i++){
                int r = rows[i];
                cout << left << setw(wx + 2) << r;
                for(int j = 0; j < (int)db[r].size(); j++){
                    cout << left << setw(cw[j] + 2) << db[r][j];
                }
                cout << "\n";
            }
        }
    }

    // Babelbo :: conditions
    namespace cond
    {
        enum class kind { cmp, and_, or_, not_ };
        enum class op { eq, ne, lt, le, gt, ge, contains, starts, ends, empty_, notempty };

        struct node {
            kind k = kind::cmp;
            op o = op::eq;
            int col = -1;
            string value;
            vector<node> kids;
        };

        bool parseop(const string& s, op& o){
            if(s == "=" || s == "==") o = op::eq;
            else if(s == "!=") o = op::ne;
            else if(s == "<") o = op::lt;
            else if(s == "<=") o = op::le;
            else if(s == ">") o = op::gt;
            else if(s == ">=") o = op::ge;
            else if(s == "contains") o = op::contains;
            else if(s == "starts") o = op::starts;
            else if(s == "ends") o = op::ends;
            else if(s == "empty") o = op::empty_;
            else if(s == "notempty") o = op::notempty;
            else return false;
            return true;
        }

        struct parser {
            const vector<string>& tok;
            size_t pos = 0;
            string err;

            parser(const vector<string>& t) : tok(t) {}

            bool end() const { return pos >= tok.size(); }
            const string& peek() const { return tok[pos]; }

            bool parsecmp(node& out){
                if(end()){
                    err = "expected column";
                    return false;
                }
                string ct = tok[pos++];
                int col;
                if(!resolvecol(ct, col, err)) return false;
                if(end()){
                    err = "expected operator";
                    return false;
                }
                string ot = tok[pos++];
                op o;
                if(!parseop(ot, o)){
                    err = "unknown operator: " + ot;
                    return false;
                }
                out.k = kind::cmp;
                out.o = o;
                out.col = col;
                if(o == op::empty_ || o == op::notempty) return true;
                if(end()){
                    err = "expected value";
                    return false;
                }
                if(peek() == "and" || peek() == "or" || peek() == ")"){
                    err = "expected value";
                    return false;
                }
                out.value = tok[pos++];
                return true;
            }

            bool parseunary(node& out){
                if(!end() && peek() == "not"){
                    pos++;
                    node child;
                    if(!parseunary(child)) return false;
                    out.k = kind::not_;
                    out.kids.clear();
                    out.kids.push_back(child);
                    return true;
                }
                if(!end() && peek() == "("){
                    pos++;
                    if(!parseor(out)) return false;
                    if(end() || peek() != ")"){
                        err = "expected )";
                        return false;
                    }
                    pos++;
                    return true;
                }
                return parsecmp(out);
            }

            bool parseand(node& out){
                node first;
                if(!parseunary(first)) return false;
                vector<node> kids;
                kids.push_back(first);
                while(!end() && peek() == "and"){
                    pos++;
                    node next;
                    if(!parseunary(next)) return false;
                    kids.push_back(next);
                }
                if(kids.size() == 1){
                    out = kids[0];
                } else {
                    out.k = kind::and_;
                    out.kids = kids;
                }
                return true;
            }

            bool parseor(node& out){
                node first;
                if(!parseand(first)) return false;
                vector<node> kids;
                kids.push_back(first);
                while(!end() && peek() == "or"){
                    pos++;
                    node next;
                    if(!parseand(next)) return false;
                    kids.push_back(next);
                }
                if(kids.size() == 1){
                    out = kids[0];
                } else {
                    out.k = kind::or_;
                    out.kids = kids;
                }
                return true;
            }

            bool parse(node& out){
                if(!parseor(out)) return false;
                if(!end()){
                    err = "unexpected token: " + peek();
                    return false;
                }
                return true;
            }
        };

        bool hastextop(const node& n){
            if(n.k == kind::cmp){
                return n.o == op::contains || n.o == op::starts || n.o == op::ends;
            }
            for(int i = 0; i < (int)n.kids.size(); i++){
                if(hastextop(n.kids[i])) return true;
            }
            return false;
        }

        bool textcmp(const string& a, const string& b, bool ci){
            return sortv::cmp(a, b, false, ci) == 0;
        }

        bool evalcell(const node& n, const string& cell, bool ci, bool num){
            if(n.o == op::empty_) return cell.empty();
            if(n.o == op::notempty) return !cell.empty();

            if(n.o == op::contains || n.o == op::starts || n.o == op::ends){
                string a = cell;
                string b = n.value;
                if(ci){
                    a = sortv::lower(a);
                    b = sortv::lower(b);
                }
                if(n.o == op::contains) return a.find(b) != string::npos;
                if(n.o == op::starts) return a.rfind(b, 0) == 0;
                if(b.size() > a.size()) return false;
                return a.compare(a.size() - b.size(), b.size(), b) == 0;
            }

            double x = 0, y = 0;
            bool nx = sortv::tonum(cell, x);
            bool ny = sortv::tonum(n.value, y);
            if(num){
                if(n.o == op::eq){
                    if(nx && ny) return x == y;
                    // bool-numeric cross compare
                    int bx,by; bool bbx=sortv::tobool(cell,bx), bby=sortv::tobool(n.value,by);
                    if(bbx&&bby) return bx==by;
                    if(nx&&bby) return x==by;
                    if(bbx&&ny) return bx==y;
                    return textcmp(cell, n.value, ci);
                }
                if(n.o == op::ne){
                    if(nx && ny) return x != y;
                    int bx,by; bool bbx=sortv::tobool(cell,bx), bby=sortv::tobool(n.value,by);
                    if(bbx&&bby) return bx!=by;
                    if(nx&&bby) return x!=by;
                    if(bbx&&ny) return bx!=y;
                    return !textcmp(cell, n.value, ci);
                }
                // ordering: allow numeric/bool mix
                int bx,by; bool bbx=sortv::tobool(cell,bx), bby=sortv::tobool(n.value,by);
                double dx = nx?x:(bbx?(double)bx:0);
                double dy = ny?y:(bby?(double)by:0);
                bool okx = nx||bbx, oky = ny||bby;
                if(!okx || !oky) return false;
                x=dx; y=dy;
            } else {
                int c = sortv::cmp(cell, n.value, false, ci);
                if(n.o == op::eq) return c == 0;
                if(n.o == op::ne) return c != 0;
                if(n.o == op::lt) return c < 0;
                if(n.o == op::le) return c <= 0;
                if(n.o == op::gt) return c > 0;
                if(n.o == op::ge) return c >= 0;
                return false;
            }

            if(n.o == op::lt) return x < y;
            if(n.o == op::le) return x <= y;
            if(n.o == op::gt) return x > y;
            if(n.o == op::ge) return x >= y;
            return false;
        }

        bool eval(const node& n, const vector<string>& row, int width, bool ci, bool num){
            if(n.k == kind::and_){
                for(int i = 0; i < (int)n.kids.size(); i++){
                    if(!eval(n.kids[i], row, width, ci, num)) return false;
                }
                return true;
            }
            if(n.k == kind::or_){
                for(int i = 0; i < (int)n.kids.size(); i++){
                    if(eval(n.kids[i], row, width, ci, num)) return true;
                }
                return false;
            }
            if(n.k == kind::not_){
                return !eval(n.kids[0], row, width, ci, num);
            }

            if(n.col == -1){
                for(int j = 0; j < width; j++){
                    string cell = j < (int)row.size() ? row[j] : "";
                    if(evalcell(n, cell, ci, num)) return true;
                }
                return false;
            }
            string cell = n.col < (int)row.size() ? row[n.col] : "";
            return evalcell(n, cell, ci, num);
        }
    }

    // Babelbo :: find / where
    namespace query
    {
        bool findcmd(const vector<string>& arg){
            if(arg.size() < 2){
                cerr << "Error: wrong arguments\n";
                return false;
            }
            string value = arg[1];
            int col = -1;
            bool in = false, ci = false, num = false, str = false, substr = false, ids = false, count = false;
            for(int i = 2; i < (int)arg.size(); i++){
                if(arg[i] == "in"){
                    if(in || i + 1 >= (int)arg.size()){
                        cerr << "Error: wrong arguments\n";
                        return false;
                    }
                    in = true;
                    string err;
                    if(!resolvecol(arg[++i], col, err)){
                        cerr << "Error: " << err << "\n";
                        return false;
                    }
                } else if(arg[i] == "ci"){
                    ci = true;
                } else if(arg[i] == "num"){
                    num = true;
                } else if(arg[i] == "str"){
                    str = true;
                } else if(arg[i] == "substr"){
                    substr = true;
                } else if(arg[i] == "ids"){
                    ids = true;
                } else if(arg[i] == "count"){
                    count = true;
                } else {
                    cerr << "Error: wrong arguments\n";
                    return false;
                }
            }
            if(num && str){
                cerr << "Error: num and str cannot be used together\n";
                return false;
            }
            if(ids && count){
                cerr << "Error: ids and count cannot be used together\n";
                return false;
            }
            if(num && substr){
                cerr << "Error: num cannot be used with substr\n";
                return false;
            }
            int w = maxwidth();
            string needle = value;
            if(ci && substr) needle = sortv::lower(needle);
            vector<int> rows;
            for(int i = 1; i < (int)db.size(); i++){
                bool ok = false;
                int from = col == -1 ? 0 : col;
                int to = col == -1 ? w : col + 1;
                for(int j = from; j < to; j++){
                    string cell = j < (int)db[i].size() ? db[i][j] : "";
                    if(substr){
                        if(ci) cell = sortv::lower(cell);
                        if(cell.find(needle) != string::npos){
                            ok = true;
                            break;
                        }
                    } else {
                        double x = 0, y = 0;
                        bool nx = sortv::tonum(cell, x);
                        bool ny = sortv::tonum(value, y);
                        bool eq;
                        if(num && nx && ny) eq = x == y;
                        else {
                            int bx,by; bool bbx=sortv::tobool(cell,bx), bby=sortv::tobool(value,by);
                            if(num && ((nx&&bby)||(bbx&&ny))) eq = (nx?x:(double)bx) == (ny?y:(double)by);
                            else if(num && bbx && bby) eq = bx == by;
                            else eq = sortv::cmp(cell, value, false, ci) == 0;
                        }
                        if(eq){
                            ok = true;
                            break;
                        }
                    }
                }
                if(ok) rows.push_back(i);
            }
            if(count){
                cout << rows.size() << "\n";
            } else if(ids){
                for(int i = 0; i < (int)rows.size(); i++){
                    cout << rows[i] << "\n";
                }
            } else {
                view::printrows(rows, false);
            }
            return true;
        }

        bool wherecmd(const vector<string>& arg){
            if(arg.size() < 2){
                cerr << "Error: wrong arguments\n";
                return false;
            }
            bool ci = false, num = false, str = false, ids = false, count = false;
            size_t end = arg.size();
            while(end > 1){
                string t = arg[end - 1];
                if(t == "ci"){
                    ci = true;
                    end--;
                } else if(t == "num"){
                    num = true;
                    end--;
                } else if(t == "str"){
                    str = true;
                    end--;
                } else if(t == "ids"){
                    ids = true;
                    end--;
                } else if(t == "count"){
                    count = true;
                    end--;
                } else {
                    break;
                }
            }
            if(num && str){
                cerr << "Error: num and str cannot be used together\n";
                return false;
            }
            if(ids && count){
                cerr << "Error: ids and count cannot be used together\n";
                return false;
            }
            if(end <= 1){
                cerr << "Error: wrong arguments\n";
                return false;
            }
            vector<string> tokens(arg.begin() + 1, arg.begin() + end);
            int w = maxwidth();
            cond::node root;
            cond::parser p(tokens);
            if(!p.parse(root)){
                cerr << "Error: " << p.err << "\n";
                return false;
            }
            if(num && cond::hastextop(root)){
                cerr << "Error: num cannot be used with contains/starts/ends\n";
                return false;
            }
            vector<int> rows;
            for(int i = 1; i < (int)db.size(); i++){
                if(cond::eval(root, db[i], w, ci, num)){
                    rows.push_back(i);
                }
            }
            if(count){
                cout << rows.size() << "\n";
            } else if(ids){
                for(int i = 0; i < (int)rows.size(); i++){
                    cout << rows[i] << "\n";
                }
            } else {
                view::printrows(rows, false);
            }
            return true;
        }
    }
    
    namespace uniqv
    {
        string keyval(string s, bool num, bool ci){
            if(num){
                double x;
                if(sortv::tonum(s, x)){
                    // by babelbo :: normalize numeric key (ints and floats)
                    long long ix;
                    if(sortv::toint64(s, ix)) return to_string(ix);
                    ostringstream oss;
                    oss << setprecision(15) << x;
                    return oss.str();
                }
                int b;
                if(sortv::tobool(s, b)) return b ? "1" : "0";
            }
            if(ci){
                s = sortv::lower(s);
            }
            return s;
        }

        string keyrow(const vector<string> &r, int w, bool num, bool ci){
            string k;
            for(int i = 0; i < w; i++){
                k += keyval(i < (int)r.size() ? r[i] : "", num, ci);
                k += '\x1f';
            }
            return k;
        }

        bool uniquevals(string col, bool ci, bool num, bool count){
            int w = 0;
            for(int i = 0; i < (int)db.size(); i++){
                w = max(w, (int)db[i].size());
            }
            int c = 0;
            if(col != "ALL"){
                string err;
                if(!resolvecol(col, c, err) || c < 0) return false;
            }
            vector<string> vals;
            vector<int> cnt;
            map<string, int> pos;
            for(int i = 1; i < (int)db.size(); i++){
                string key, shown;
                if(col == "ALL"){
                    key = keyrow(db[i], w, num, ci);
                    for(int j = 0; j < (int)db[i].size(); j++){
                        if(j != 0) shown += ' ';
                        shown += db[i][j];
                    }
                } else {
                    bool has = c < (int)db[i].size();
                    key = keyval(has ? db[i][c] : "", num, ci);
                    shown = has ? db[i][c] : "";
                }
                if(pos.find(key) == pos.end()){
                    pos[key] = (int)vals.size();
                    vals.push_back(shown);
                    cnt.push_back(1);
                } else {
                    cnt[pos[key]]++;
                }
            }
            for(int i = 0; i < (int)vals.size(); i++){
                if(count){
                    cout << vals[i] << " " << cnt[i] << "\n";
                } else {
                    cout << vals[i] << "\n";
                }
            }
            return true;
        }
    } 
    
    namespace renamev
    {
        bool renamecol(string col, string name){
            if(db.empty() || db[0].empty() || name.empty()) return false;
            int w = (int)db[0].size();
            int c = -1;
            long long x;
            if(sortv::toint64(col, x)){
                if(x < 0 || x >= w) return false;
                c = (int)x;
            } else {
                for(int i = 0; i < w; i++){
                    if(db[0][i] == col){
                        c = i;
                        break;
                    }
                }
                if(c < 0) return false;
            }
            for(int i = 0; i < w; i++){
                if(i != c && db[0][i] == name) return false;
            }
            db[0][c] = name;
            return true;
        }
    } 
    
    namespace replacev
    {
        int replacevals(string col, string oldv, string newv, bool ci, bool num){
            int w = 0;
            for(int i = 0; i < (int)db.size(); i++){
                w = max(w, (int)db[i].size());
            }
            int c = -1;
            if(col != "ALL"){
                string err;
                if(!resolvecol(col, c, err) || c < 0) return -1;
            }
            string key = uniqv::keyval(oldv, num, ci);
            int cnt = 0;
            for(int i = 1; i < (int)db.size(); i++){
                if(c < 0){
                    for(int j = 0; j < (int)db[i].size(); j++){
                        if(uniqv::keyval(db[i][j], num, ci) == key && db[i][j] != newv){
                            db[i][j] = newv;
                            cnt++;
                        }
                    }
                } else if(c < (int)db[i].size()){
                    if(uniqv::keyval(db[i][c], num, ci) == key && db[i][c] != newv){
                        db[i][c] = newv;
                        cnt++;
                    }
                }
            }
            return cnt;
        }
    } 
    
    namespace del{
        void del(int x, int y){
            if (x > 0 && x < (int)db.size() && y >= 0 && y < (int)db[x].size()) {
                db[x][y] = "";
            }
        }

        void delrow(int x){
            if (x > 0 && x < (int)db.size()) {
                db[x].clear();
            }
        }

        void delcol(int x){
            if (x < 0) return;
            for(int i = 0; i < (int)db.size(); i++){
                if (x < (int)db[i].size()) {
                    db[i].erase(db[i].begin() + x);
                }
            }
        }
    } 

    vector<string> splitline(const string& line){
        // by babelbo :: quoted args in scripts
        return codec::split(line);
    }

    struct scriptflags {
        bool ci = false;
        bool num = false;
        bool str = false;
    };

    bool scriptcond(const vector<string>& tok, size_t start, cond::node& root, scriptflags& flags, string& err){
        size_t end = tok.size();
        while(end > start){
            string t = tok[end - 1];
            if(t == "ci"){
                flags.ci = true;
                end--;
            } else if(t == "num"){
                flags.num = true;
                end--;
            } else if(t == "str"){
                flags.str = true;
                end--;
            } else {
                break;
            }
        }
        if(flags.num && flags.str){
            err = "num and str cannot be used together";
            return false;
        }
        if(end <= start){
            err = "expected condition";
            return false;
        }
        vector<string> ct(tok.begin() + start, tok.begin() + end);
        cond::parser p(ct);
        if(!p.parse(root)){
            err = p.err;
            return false;
        }
        if(flags.num && cond::hastextop(root)){
            err = "num cannot be used with contains/starts/ends";
            return false;
        }
        return true;
    }

    bool hasmatch(const cond::node& root, bool ci, bool num){
        int w = maxwidth();
        for(int i = 1; i < (int)db.size(); i++){
            if(cond::eval(root, db[i], w, ci, num)) return true;
        }
        return false;
    }

    // Babelbo :: script engine
    bool validatescript(const vector<string>& lines, string& err){
        vector<int> stack;
        for(int l = 0; l < (int)lines.size(); l++){
            vector<string> tok = splitline(lines[l]);
            if(tok.empty() || tok[0].empty() || tok[0][0] == '#') continue;
            if(tok[0] == "if"){
                if(tok.size() < 2){
                    err = "expected condition";
                    return false;
                }
                stack.push_back(0);
            } else if(tok[0] == "elif"){
                if(tok.size() < 2){
                    err = "expected condition";
                    return false;
                }
                if(stack.empty()){
                    err = "unexpected elif";
                    return false;
                }
                if(stack.back() == 2){
                    err = "elif after else";
                    return false;
                }
            } else if(tok[0] == "else"){
                if(tok.size() != 1){
                    err = "wrong else";
                    return false;
                }
                if(stack.empty()){
                    err = "unexpected else";
                    return false;
                }
                if(stack.back() == 2){
                    err = "duplicate else";
                    return false;
                }
                stack.back() = 2;
            } else if(tok[0] == "end"){
                if(tok.size() != 1){
                    err = "wrong end";
                    return false;
                }
                if(stack.empty()){
                    err = "unexpected end";
                    return false;
                }
                stack.pop_back();
            }
        }
        if(!stack.empty()){
            err = "missing end";
            return false;
        }
        return true;
    }

    enum class blockend { eof, end_, elif_, else_ };
    bool runscript(const string& path, int depth = 0);
    bool execscriptcmd(const vector<string>& tok, int depth, bool& ok);

    blockend execblock(const vector<string>& lines, size_t& i, bool execute, int depth, bool& ok){
        while(i < lines.size()){
            vector<string> tok = splitline(lines[i]);
            if(tok.empty() || tok[0].empty() || tok[0][0] == '#'){
                i++;
                continue;
            }
            if(tok[0] == "end"){
                if(tok.size() != 1){
                    cerr << "Error: wrong end\n";
                    ok = false;
                    return blockend::eof;
                }
                return blockend::end_;
            }
            if(tok[0] == "elif"){
                return blockend::elif_;
            }
            if(tok[0] == "else"){
                if(tok.size() != 1){
                    cerr << "Error: wrong else\n";
                    ok = false;
                    return blockend::eof;
                }
                return blockend::else_;
            }
            if(tok[0] == "if"){
                bool taken = false;
                bool done = false;
                if(execute){
                    scriptflags flags;
                    string err;
                    cond::node root;
                    if(!scriptcond(tok, 1, root, flags, err)){
                        cerr << "Error: " << err << "\n";
                        ok = false;
                        return blockend::eof;
                    }
                    taken = hasmatch(root, flags.ci, flags.num);
                    done = taken;
                }
                i++;
                blockend be = execblock(lines, i, taken, depth, ok);
                if(!ok) return blockend::eof;
                while(be == blockend::elif_){
                    bool etaken = false;
                    if(execute && !done){
                        vector<string> et = splitline(lines[i]);
                        scriptflags ef;
                        string eerr;
                        cond::node eroot;
                        if(!scriptcond(et, 1, eroot, ef, eerr)){
                            cerr << "Error: " << eerr << "\n";
                            ok = false;
                            return blockend::eof;
                        }
                        etaken = hasmatch(eroot, ef.ci, ef.num);
                    }
                    done = done || etaken;
                    i++;
                    be = execblock(lines, i, etaken, depth, ok);
                    if(!ok) return blockend::eof;
                }
                if(be == blockend::else_){
                    i++;
                    be = execblock(lines, i, execute && !done, depth, ok);
                    if(!ok) return blockend::eof;
                }
                if(be == blockend::eof){
                    cerr << "Error: missing end\n";
                    ok = false;
                    return blockend::eof;
                }
                if(be != blockend::end_){
                    cerr << "Error: unexpected elif/else\n";
                    ok = false;
                    return blockend::eof;
                }
                i++;
                continue;
            }
            if(execute && !execscriptcmd(tok, depth, ok)){
                return blockend::eof;
            }
            i++;
        }
        return blockend::eof;
    }

    bool execscriptcmd(const vector<string>& tok, int depth, bool& ok){
        if(tok[0] == "run"){
            if(tok.size() != 2){
                cerr << "Error: wrong arguments\n";
                ok = false;
                return false;
            }
            if(!runscript(tok[1], depth + 1)){
                ok = false;
                return false;
            }
            return true;
        }
        vector<string> saved = args;
        args = tok;
        bool changed = interpretator(tok[0]);
        args = saved;
        if(changed) f::write();
        return true;
    }

    bool runscript(const string& path, int depth){
        if(depth > 16){
            cerr << "Error: script nesting too deep\n";
            return false;
        }
        ifstream script(path);
        if(!script.is_open()){
            cerr << "Error: cannot open script: " << path << "\n";
            return false;
        }
        vector<string> lines;
        string line;
        while(getline(script, line)){
            if(!line.empty() && line.back() == '\r') line.pop_back();
            lines.push_back(line);
        }
        string err;
        if(!validatescript(lines, err)){
            cerr << "Error: " << err << "\n";
            return false;
        }
        size_t i = 0;
        bool ok = true;
        blockend be = execblock(lines, i, true, depth, ok);
        if(!ok) return false;
        if(be != blockend::eof){
            if(be == blockend::end_) cerr << "Error: unexpected end\n";
            else if(be == blockend::elif_) cerr << "Error: unexpected elif\n";
            else cerr << "Error: unexpected else\n";
            return false;
        }
        return true;
    }
}


bool toint(int i, int &x){
    if(i >= (int)args.size()) return false;
    try{
        size_t p = 0;
        x = stoi(args[i], &p);
        return p == args[i].size();
    } catch(...){
        return false;
    }
}

// Babelbo :: command dispatch
bool interpretator(string cmd){
    bool changed = false;
    if(cmd == "read"){
        it::read();
    } else if(cmd == "getcol"){
        int id;
        if(!toint(1, id)){
            cerr << "Error: wrong arguments\n";
            return false;
        }
        it::get::getcol(id);
    } else if(cmd == "getrow"){
        int id;
        if(!toint(1, id)){
            cerr << "Error: wrong arguments\n";
            return false;
        }
        it::get::getrow(id);
    } else if(cmd == "get"){
        int x, y;
        if(!toint(1, x) || !toint(2, y)){
            cerr << "Error: wrong arguments\n";
            return false;
        }
        it::get::dbget(x, y);
    } else if(cmd == "addcol"){
        if(args.size() < 2){
            cerr << "Error: wrong arguments\n";
            return false;
        }
        it::add::addcol(args[1]);
        changed = true;
    } else if(cmd == "add"){
        if(args.size() < 2){
            cerr << "Error: wrong arguments\n";
            return false;
        }
        it::add::dbadd(args);
        changed = true;
    } else if(cmd == "set"){
        int x, y;
        if(args.size() != 4 || !toint(1, x) || !toint(2, y)){
            cerr << "Error: wrong arguments\n";
            return false;
        }
        if(it::setv::setvalue(x, y, args[3])){
            changed = true;
        }
    } else if(cmd == "setrow"){
        int x;
        if(args.size() < 3 || !toint(1, x)){
            cerr << "Error: wrong arguments\n";
            return false;
        }
        vector<string> vals;
        for(int i = 2; i < (int)args.size(); i++){
            vals.push_back(args[i]);
        }
        if(!it::setv::setrow(x, vals)){
            cerr << "Error: wrong arguments\n";
            return false;
        }
        changed = true;
    } else if(cmd == "setcol"){
        int y;
        if(args.size() < 3 || !toint(1, y)){
            cerr << "Error: wrong arguments\n";
            return false;
        }
        vector<string> vals;
        for(int i = 2; i < (int)args.size(); i++){
            vals.push_back(args[i]);
        }
        if(!it::setv::setcol(y, vals)){
            cerr << "Error: wrong arguments\n";
            return false;
        }
        changed = true;
    } else if(cmd == "renamecol" || cmd == "rename"){
        if(args.size() != 3){
            cerr << "Error: wrong arguments\n";
            return false;
        }
        if(!it::renamev::renamecol(args[1], args[2])){
            cerr << "Error: wrong arguments\n";
            return false;
        }
        changed = true;
    } else if(cmd == "replace"){
        if(args.size() < 4){
            cerr << "Error: wrong arguments\n";
            return false;
        }
        bool ci = false, num = false;
        for(int i = 4; i < (int)args.size(); i++){
            if(args[i] == "ci"){
                ci = true;
            } else if(args[i] == "num"){
                num = true;
            } else if(args[i] == "str"){
                num = false;
            } else {
                cerr << "Error: wrong arguments\n";
                return false;
            }
        }
        int n = it::replacev::replacevals(args[1], args[2], args[3], ci, num);
        if(n < 0){
            cerr << "Error: wrong arguments\n";
            return false;
        }
        if(n > 0){
            changed = true;
        }
    } else if(cmd == "sort"){
        if(args.size() < 2){
            cerr << "Error: wrong arguments\n";
            return false;
        }
        bool desc = false, num = false, ci = false, view = false;
        for(int i = 2; i < (int)args.size(); i++){
            if(args[i] == "desc"){
                desc = true;
            } else if(args[i] == "asc"){
                desc = false;
            } else if(args[i] == "num"){
                num = true;
            } else if(args[i] == "str"){
                num = false;
            } else if(args[i] == "ci"){
                ci = true;
            } else if(args[i] == "view"){
                view = true;
            } else {
                cerr << "Error: wrong arguments\n";
                return false;
            }
        }
        vector<vector<string>> saved = db;
        if(!it::sortv::sortrows(args[1], desc, num, ci)){
            cerr << "Error: wrong arguments\n";
            return false;
        }
        if(view){
            it::read();
            db = saved;
        } else {
            changed = true;
        }
    } else if(cmd == "unique" || cmd == "uniq"){
        if(args.size() < 2){
            cerr << "Error: wrong arguments\n";
            return false;
        }
        bool ci = false, num = false, count = false;
        for(int i = 2; i < (int)args.size(); i++){
            if(args[i] == "ci"){
                ci = true;
            } else if(args[i] == "num"){
                num = true;
            } else if(args[i] == "str"){
                num = false;
            } else if(args[i] == "count"){
                count = true;
            } else {
                cerr << "Error: wrong arguments\n";
                return false;
            }
        }
        if(!it::uniqv::uniquevals(args[1], ci, num, count)){
            cerr << "Error: wrong arguments\n";
            return false;
        }
    } else if(cmd == "find"){
        it::query::findcmd(args);
    } else if(cmd == "where"){
        it::query::wherecmd(args);
    } else if(cmd == "run"){
        if(args.size() != 2){
            cerr << "Error: wrong arguments\n";
            return false;
        }
        it::runscript(args[1], 0);
    } else if(cmd == "delete"){
        int x, y;
        if(!toint(1, x) || !toint(2, y)){
            cerr << "Error: wrong arguments\n";
            return false;
        }
        it::del::del(x,y);
        changed = true;
    } else if(cmd == "delrow"){
        int x;
        if(!toint(1, x)){
            cerr << "Error: wrong arguments\n";
            return false;
        }
        it::del::delrow(x);
        changed = true;
    } else if(cmd == "delcol"){
        int x;
        if(!toint(1, x)){
            cerr << "Error: wrong arguments\n";
            return false;
        }
        it::del::delcol(x);
        changed = true;
    } else if(cmd == "chdb"){
        if(args.size() != 2 || !it::dbv::setdb(args[1])){
            cerr << "Error: wrong arguments\n";
            return false;
        }
        f::init();
    } else if(cmd == "help"){
        it::help();
    } else if(cmd == "version" || cmd == "--version" || cmd == "-v"){
        cout << "Bytebox 1.1.0 (by babelbo)\n";
    } else {
        cerr << "Error: wrong command\n";
    }
    return changed;
}

int main(int argc, char* argv[]){
    if(argc < 2){
        cerr << "Error: No arguments\n";
        return 1;
    }
    for(int i = 1; i < argc; i++)
        args.push_back(argv[i]);
    f::init();
    string cmd = args[0];
    if(interpretator(cmd)){
        f::write();
    }
    return 0;
}

// Babelbo :: end of file

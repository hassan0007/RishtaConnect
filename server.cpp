// ============================================================
//  RishtaConnect - C++ HTTP Backend Server
//  Requires: cpp-httplib (single header) - download from:
//  https://github.com/yhirose/cpp-httplib/releases
//  Place httplib.h in the same folder as this file.
//
//  Compile (MSVC):
//    cl server.cpp /EHsc /std:c++17 winhttp.lib ws2_32.lib /Fe:server.exe
//  Compile (MinGW/g++):
//    g++ server.cpp -o server.exe -lwinhttp -lws2_32 -std=c++17
//
//  Run: server.exe
//  Then open browser at: http://localhost:8080
// ======================================================

#include "httplib.h"

#include <iostream>
#include <string>
#include <sstream>
#include <vector>
#include <stdexcept>
#include <windows.h>
#include <winhttp.h>

#pragma comment(lib, "winhttp.lib")
#pragma comment(lib, "ws2_32.lib")

using namespace std;

// ===================== CONFIG =====================
const wstring GROQ_API_KEY = L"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";
const wstring GROQ_HOST    = L"api.groq.com";

// ================= HELPERS =================
string jsonEscape(const string& s) {
    string out;
    for (char c : s) {
        if      (c == '"')  out += "\\\"";
        else if (c == '\\') out += "\\\\";
        else if (c == '\n') out += "\\n";
        else if (c == '\r') out += "\\r";
        else if (c == '\t') out += "\\t";
        else                out += c;
    }
    return out;
}

// Extract a JSON string field value (simple parser)
string extractJsonField(const string& json, const string& key) {
    string search = "\"" + key + "\":\"";
    size_t pos = json.find(search);
    if (pos == string::npos) {
        search = "\"" + key + "\": \"";
        pos = json.find(search);
    }
    if (pos == string::npos) return "";
    pos += search.size();
    string result;
    bool esc = false;
    for (size_t i = pos; i < json.size(); i++) {
        if (esc) {
            switch (json[i]) {
                case 'n': result += '\n'; break;
                case 't': result += '\t'; break;
                case '"': result += '"';  break;
                default:  result += '\\'; result += json[i]; break;
            }
            esc = false;
        } else if (json[i] == '\\') {
            esc = true;
        } else if (json[i] == '"') {
            break;
        } else {
            result += json[i];
        }
    }
    return result;
}

// ================= WINHTTP POST =================
string httpPost(const wstring& host, const wstring& path,
                const string& body, const wstring& authHeader) {

    HINTERNET hSession = WinHttpOpen(L"RishtaConnect/2.0",
        WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
        WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!hSession) throw runtime_error("WinHttpOpen failed");

    HINTERNET hConnect = WinHttpConnect(hSession, host.c_str(),
        INTERNET_DEFAULT_HTTPS_PORT, 0);
    if (!hConnect) { WinHttpCloseHandle(hSession); throw runtime_error("WinHttpConnect failed"); }

    HINTERNET hRequest = WinHttpOpenRequest(hConnect, L"POST", path.c_str(),
        NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE);
    if (!hRequest) {
        WinHttpCloseHandle(hConnect); WinHttpCloseHandle(hSession);
        throw runtime_error("WinHttpOpenRequest failed");
    }

    wstring headers = L"Content-Type: application/json\r\n" + authHeader + L"\r\n";

    BOOL ok = WinHttpSendRequest(hRequest,
        headers.c_str(), (DWORD)-1,
        (LPVOID)body.c_str(), (DWORD)body.size(), (DWORD)body.size(), 0);

    if (!ok || !WinHttpReceiveResponse(hRequest, NULL)) {
        WinHttpCloseHandle(hRequest); WinHttpCloseHandle(hConnect); WinHttpCloseHandle(hSession);
        throw runtime_error("HTTP send/receive failed");
    }

    string response;
    DWORD available = 0;
    while (WinHttpQueryDataAvailable(hRequest, &available) && available > 0) {
        vector<char> buf(available + 1, 0);
        DWORD read = 0;
        WinHttpReadData(hRequest, buf.data(), available, &read);
        response.append(buf.data(), read);
    }

    WinHttpCloseHandle(hRequest);
    WinHttpCloseHandle(hConnect);
    WinHttpCloseHandle(hSession);
    return response;
}

// ================= GROQ CALL =================
string askGroq(const string& prompt) {
    const wstring path       = L"/openai/v1/chat/completions";
    const wstring authHeader = L"Authorization: Bearer " + GROQ_API_KEY;

    string body =
        "{"
        "\"model\":\"llama-3.3-70b-versatile\","
        "\"max_tokens\":1000,"
        "\"messages\":["
            "{\"role\":\"user\",\"content\":\"" + jsonEscape(prompt) + "\"}"
        "]"
        "}";

    string raw;
    try {
        raw = httpPost(GROQ_HOST, path, body, authHeader);
    } catch (const exception& e) {
        return string("Network error: ") + e.what();
    }

    // Extract content from response
    const string marker1 = "\"content\": \"";
    const string marker2 = "\"content\":\"";
    size_t start = raw.find(marker1);
    size_t mlen  = marker1.size();
    if (start == string::npos) { start = raw.find(marker2); mlen = marker2.size(); }
    if (start == string::npos) return "Could not parse AI response.";

    start += mlen;
    string result;
    bool esc = false;
    for (size_t i = start; i < raw.size(); i++) {
        if (esc) {
            switch (raw[i]) {
                case 'n': result += '\n'; break;
                case 't': result += '\t'; break;
                case '"': result += '"';  break;
                default:  result += '\\'; result += raw[i]; break;
            }
            esc = false;
        } else if (raw[i] == '\\') {
            esc = true;
        } else if (raw[i] == '"') {
            break;
        } else {
            result += raw[i];
        }
    }
    return result;
}

// ================= BUILD PROMPT =================
string buildPrompt(
    const string& mName, int mAge, const string& mCity, const string& mCaste,
    const string& mEdu, const string& mProf, const string& mSalary,
    const string& mLikes, const string& mDislikes,
    const string& fName, int fAge, const string& fCity, const string& fCaste,
    const string& fEdu, const string& fProf, const string& fSalary,
    const string& fLikes, const string& fDislikes)
{
    stringstream p;
    p << "You are an expert matchmaking advisor for RishtaConnect, a South Asian matrimonial system.\n\n"
      << "Analyze the compatibility between these two individuals and provide an AI-based match score.\n\n"
      << "MALE  : Name=" << mName << ", Age=" << mAge << ", City=" << mCity
      << ", Caste=" << mCaste << ", Education=" << mEdu << ", Profession=" << mProf
      << ", Salary=" << mSalary << " PKR, Likes=" << mLikes << ", Dislikes=" << mDislikes << "\n\n"
      << "FEMALE: Name=" << fName << ", Age=" << fAge << ", City=" << fCity
      << ", Caste=" << fCaste << ", Education=" << fEdu << ", Profession=" << fProf
      << ", Salary=" << fSalary << " PKR, Likes=" << fLikes << ", Dislikes=" << fDislikes << "\n\n"
      << "Please provide your response in this exact format:\n\n"
      << "AI MATCH SCORE: [X/100]\n\n"
      << "SCORING BREAKDOWN:\n"
      << "  - Location Compatibility   : [X/20] - [reason]\n"
      << "  - Cultural Compatibility   : [X/20] - [reason]\n"
      << "  - Educational Compatibility: [X/20] - [reason]\n"
      << "  - Financial Compatibility  : [X/20] - [reason]\n"
      << "  - Lifestyle Compatibility  : [X/20] - [reason]\n\n"
      << "COMPATIBILITY SUMMARY:\n"
      << "[2-3 sentences about overall compatibility]\n\n"
      << "STRENGTHS:\n- [strength 1]\n- [strength 2]\n- [strength 3]\n\n"
      << "POTENTIAL CHALLENGES:\n- [challenge 1]\n- [challenge 2]\n\n"
      << "VERDICT: [Highly Compatible (80-100) / Compatible (60-79) / Neutral (40-59) / Not Recommended (below 40)]\n\n"
      << "ADVICE FOR FAMILIES:\n[One warm, culturally sensitive piece of advice]\n\n"
      << "Tone: warm, respectful, and culturally sensitive to South Asian values.";
    return p.str();
}

// ================= MAIN =================
int main() {
    httplib::Server svr;

    // Serve the frontend HTML
    svr.Get("/", [](const httplib::Request&, httplib::Response& res) {
        // Read index.html from same directory
        FILE* f = fopen("index.html", "rb");
        if (!f) {
            res.status = 404;
            res.set_content("index.html not found. Place it in the same folder as server.exe", "text/plain");
            return;
        }
        fseek(f, 0, SEEK_END);
        long sz = ftell(f);
        rewind(f);
        string html(sz, '\0');
        fread(&html[0], 1, sz, f);
        fclose(f);
        res.set_content(html, "text/html");
    });

    // ── POST /api/match ──────────────────────────────────────────
    // Accepts JSON body with male/female profile fields
    // Returns JSON: { "result": "...", "error": "" }
    svr.Post("/api/match", [](const httplib::Request& req, httplib::Response& res) {
        res.set_header("Access-Control-Allow-Origin", "*");

        // Simple field extraction from JSON body
        auto getStr = [&](const string& key) { return extractJsonField(req.body, key); };
        auto getInt = [&](const string& key) -> int {
            string v = getStr(key);
            return v.empty() ? 0 : stoi(v);
        };

        string mName    = getStr("mName");
        int    mAge     = getInt("mAge");
        string mCity    = getStr("mCity");
        string mCaste   = getStr("mCaste");
        string mEdu     = getStr("mEdu");
        string mProf    = getStr("mProf");
        string mSalary  = getStr("mSalary");
        string mLikes   = getStr("mLikes");
        string mDislikes= getStr("mDislikes");

        string fName    = getStr("fName");
        int    fAge     = getInt("fAge");
        string fCity    = getStr("fCity");
        string fCaste   = getStr("fCaste");
        string fEdu     = getStr("fEdu");
        string fProf    = getStr("fProf");
        string fSalary  = getStr("fSalary");
        string fLikes   = getStr("fLikes");
        string fDislikes= getStr("fDislikes");

        string prompt = buildPrompt(
            mName, mAge, mCity, mCaste, mEdu, mProf, mSalary, mLikes, mDislikes,
            fName, fAge, fCity, fCaste, fEdu, fProf, fSalary, fLikes, fDislikes
        );

        cout << "[Request] Matching " << mName << " & " << fName << endl;
        string aiResult = askGroq(prompt);

        // Return JSON response
        string jsonResp = "{\"result\":\"" + jsonEscape(aiResult) + "\",\"error\":\"\"}";
        res.set_content(jsonResp, "application/json");
    });

    // Handle preflight CORS
    svr.Options("/api/match", [](const httplib::Request&, httplib::Response& res) {
        res.set_header("Access-Control-Allow-Origin", "*");
        res.set_header("Access-Control-Allow-Methods", "POST, OPTIONS");
        res.set_header("Access-Control-Allow-Headers", "Content-Type");
        res.status = 204;
    });

    cout << "=========================================\n";
    cout << "   RishtaConnect Server running...\n";
    cout << "   Open http://localhost:8080 in browser\n";
    cout << "=========================================\n";

    svr.listen("0.0.0.0", 8080);
    return 0;
}

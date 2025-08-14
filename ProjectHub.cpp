// ProjectHub.cpp
// Compile: g++ -std=c++17 ProjectHub.cpp -o projecthub
// Run: ./projecthub

#include <iostream>
#include <fstream>
#include <sstream>
#include <vector>
#include <string>
#include <algorithm>
#include <chrono>
#include <ctime>
#include <filesystem>
#include <memory>
#include <exception>
#include <iomanip>

namespace fs = std::filesystem;
using namespace std;

// ----------------- Utilities -----------------
vector<string> split(const string &s, char delim) {
    vector<string> out;
    string cur;
    for (char c : s) {
        if (c == delim) {
            out.push_back(cur);
            cur.clear();
        } else cur.push_back(c);
    }
    out.push_back(cur);
    return out;
}

string join(const vector<string>& v, char delim) {
    string out;
    for (size_t i=0;i<v.size();++i){
        out += v[i];
        if (i+1<v.size()) out.push_back(delim);
    }
    return out;
}

string nowReadable(std::time_t t) {
    std::tm *tm_ptr = std::localtime(&t);
    char buf[64];
    std::strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", tm_ptr);
    return string(buf);
}

long long nowEpoch() {
    return std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
}

// ----------------- Domain models -----------------
struct Student {
    int id = 0;
    string name;
    string email;
    vector<string> certificates;
};

struct Project {
    int id = 0;
    string title;
    string description;
    int ownerId = 0;
    vector<string> tags;
    string status = "ongoing";
    std::time_t created_at = 0;
};

// ----------------- Database (file-backed) -----------------
class Database {
    vector<Student> students;
    vector<Project> projects;
    string dataDir = "data";
    string studentsFile;
    string projectsFile;
    int nextStudentId = 1;
    int nextProjectId = 1;

public:
    Database() {
        studentsFile = dataDir + "/students.db";
        projectsFile = dataDir + "/projects.db";
        try {
            fs::create_directories(dataDir);
        } catch (...) {}
        loadAll();
    }

    // Load & Save
    void loadAll() {
        loadStudents();
        loadProjects();
        // set next ids
        for (auto &s: students) nextStudentId = max(nextStudentId, s.id+1);
        for (auto &p: projects) nextProjectId = max(nextProjectId, p.id+1);
    }

    void saveAll() {
        saveStudents();
        saveProjects();
    }

    void loadStudents() {
        students.clear();
        ifstream in(studentsFile);
        if (!in.is_open()) return;
        string line;
        while (getline(in, line)) {
            if(line.empty()) continue;
            // format: id|name|email|cert1;cert2;...
            auto parts = split(line, '|');
            if (parts.size() < 4) continue;
            Student s;
            s.id = stoi(parts[0]);
            s.name = parts[1];
            s.email = parts[2];
            if (!parts[3].empty()) s.certificates = split(parts[3], ';');
            students.push_back(s);
        }
        in.close();
    }

    void saveStudents() {
        ofstream out(studentsFile, ios::trunc);
        if (!out.is_open()) throw runtime_error("Cannot write students file");
        for (auto &s: students) {
            out << s.id << '|' << s.name << '|' << s.email << '|' << join(s.certificates, ';') << '\n';
        }
        out.close();
    }

    void loadProjects() {
        projects.clear();
        ifstream in(projectsFile);
        if (!in.is_open()) return;
        string line;
        while (getline(in, line)) {
            if(line.empty()) continue;
            // format: id|title|description|ownerId|tag1;tag2|status|created_at_epoch
            auto parts = split(line, '|');
            if (parts.size() < 7) continue;
            Project p;
            p.id = stoi(parts[0]);
            p.title = parts[1];
            p.description = parts[2];
            p.ownerId = stoi(parts[3]);
            if (!parts[4].empty()) p.tags = split(parts[4], ';');
            p.status = parts[5];
            p.created_at = (std::time_t)stoll(parts[6]);
            projects.push_back(p);
        }
        in.close();
    }

    void saveProjects() {
        ofstream out(projectsFile, ios::trunc);
        if (!out.is_open()) throw runtime_error("Cannot write projects file");
        for (auto &p: projects) {
            out << p.id << '|' << p.title << '|' << p.description << '|' << p.ownerId << '|'
                << join(p.tags, ';') << '|' << p.status << '|' << (long long)p.created_at << '\n';
        }
        out.close();
    }

    // Student operations
    Student addStudent(const string& name, const string& email) {
        Student s;
        s.id = nextStudentId++;
        s.name = name;
        s.email = email;
        students.push_back(s);
        saveStudents();
        return s;
    }
    bool removeStudent(int id) {
        auto it = remove_if(students.begin(), students.end(), [&](const Student& s){ return s.id == id;});
        if (it==students.end()) return false;
        students.erase(it, students.end());
        // also remove projects owned by this student
        projects.erase(remove_if(projects.begin(), projects.end(), [&](const Project& p){ return p.ownerId==id;}), projects.end());
        saveStudents(); saveProjects();
        return true;
    }
    Student* findStudentById(int id) {
        for (auto &s: students) if (s.id==id) return &s;
        return nullptr;
    }
    vector<Student> listStudents() { return students; }
    void addCertificateToStudent(int id, const string& cert) {
        Student* s = findStudentById(id);
        if (!s) throw runtime_error("Student not found");
        s->certificates.push_back(cert);
        saveStudents();
    }

    // Project ops
    Project addProject(const string& title, const string& desc, int ownerId, const vector<string>& tags) {
        Project p;
        p.id = nextProjectId++;
        p.title = title;
        p.description = desc;
        p.ownerId = ownerId;
        p.tags = tags;
        p.status = "ongoing";
        p.created_at = (std::time_t)nowEpoch();
        projects.push_back(p);
        saveProjects();
        return p;
    }
    bool removeProject(int id) {
        auto it = remove_if(projects.begin(), projects.end(), [&](const Project& p){ return p.id == id;});
        if (it==projects.end()) return false;
        projects.erase(it, projects.end());
        saveProjects();
        return true;
    }
    Project* findProjectById(int id) {
        for (auto &p: projects) if (p.id==id) return &p;
        return nullptr;
    }
    vector<Project> listProjects() { return projects; }

    vector<Project> projectsOfStudent(int studentId) {
        vector<Project> out;
        for (auto &p: projects) if (p.ownerId==studentId) out.push_back(p);
        return out;
    }

    // basic search by title (linear)
    vector<Project> searchProjectsByTitle(const string &needle) {
        vector<Project> out;
        string low = needle;
        transform(low.begin(), low.end(), low.begin(), ::tolower);
        for (auto &p: projects) {
            string t = p.title;
            transform(t.begin(), t.end(), t.begin(), ::tolower);
            if (t.find(low) != string::npos) out.push_back(p);
        }
        return out;
    }
};

// ----------------- Simple File System Simulation -----------------
class FileSystemSim {
    string storageDir = "storage";
public:
    FileSystemSim() {
        try { fs::create_directories(storageDir); } catch(...) {}
    }
    bool createFile(const string& filename, const string& content) {
        ofstream out(storageDir + "/" + filename, ios::trunc);
        if (!out.is_open()) return false;
        out << content;
        out.close();
        return true;
    }
    string readFile(const string& filename) {
        ifstream in(storageDir + "/" + filename);
        if (!in.is_open()) throw runtime_error("file not found");
        stringstream ss; ss << in.rdbuf(); in.close();
        return ss.str();
    }
    bool deleteFile(const string& filename) {
        return fs::remove(storageDir + "/" + filename);
    }
    vector<string> listFiles() {
        vector<string> out;
        for (auto &p: fs::directory_iterator(storageDir)) {
            if (fs::is_regular_file(p.path())) out.push_back(p.path().filename().string());
        }
        sort(out.begin(), out.end());
        return out;
    }
};

// ----------------- Application UI -----------------
void pause(){ cout << "\nPress Enter to continue..."; cin.ignore(std::numeric_limits<std::streamsize>::max(),'\n'); }

void showStudent(const Student& s) {
    cout << "ID: " << s.id << " | " << s.name << " | " << s.email << "\n";
    if (!s.certificates.empty()) {
        cout << " Certificates: ";
        for (auto &c: s.certificates) cout << c << " ; ";
        cout << "\n";
    }
}

void showProject(const Project& p) {
    cout << "ID: " << p.id << " | " << p.title << " | OwnerID: " << p.ownerId << " | Status: " << p.status << "\n";
    cout << " Tags: " << join(p.tags, ';') << " | Created: " << nowReadable(p.created_at) << "\n";
    cout << " Desc: " << p.description << "\n";
}

void generateResumeForStudent(Database &db, int sid) {
    Student* s = db.findStudentById(sid);
    if (!s) { cout << "Student not found\n"; return; }
    fs::create_directories("resumes");
    string fname = string("resumes/resume_") + to_string(sid) + ".txt";
    ofstream out(fname, ios::trunc);
    out << "RESUME - " << s->name << "\n";
    out << "Email: " << s->email << "\n\n";
    out << "Certificates:\n";
    if (s->certificates.empty()) out << " - None\n";
    else for (auto &c: s->certificates) out << " - " << c << "\n";
    out << "\nProjects:\n";
    auto projects = db.projectsOfStudent(sid);
    if (projects.empty()) out << " - None\n";
    else {
        for (auto &p: projects) {
            out << " * " << p.title << " (" << p.status << ") - Created: " << nowReadable(p.created_at) << "\n";
            out << "    " << p.description << "\n";
            if (!p.tags.empty()) out << "    Tags: " << join(p.tags, ';') << "\n";
        }
    }
    out << "\nGenerated: " << nowReadable((std::time_t)nowEpoch()) << "\n";
    out.close();
    cout << "Resume generated: " << fname << "\n";
}

// Demo bubble sort by project title (educational)
void bubbleSortProjectsByTitle(vector<Project>& arr) {
    bool swapped=true;
    for (size_t i=0; i < arr.size() && swapped; ++i) {
        swapped = false;
        for (size_t j=0; j+1 < arr.size()-i; ++j) {
            if (arr[j].title > arr[j+1].title) {
                swap(arr[j], arr[j+1]);
                swapped = true;
            }
        }
    }
}

// case-insensitive comparator
bool cmpTitleAsc(const Project& a, const Project& b) {
    string A=a.title, B=b.title;
    transform(A.begin(), A.end(), A.begin(), ::tolower);
    transform(B.begin(), B.end(), B.begin(), ::tolower);
    return A < B;
}

// ----------------- Main Loop -----------------
int mainMenu() {
    cout << "\n=== ProjectHub - College Project Manager ===\n";
    cout << "1) Students - Add / List / Delete / Add Certificate\n";
    cout << "2) Projects - Add / List / Delete / Search / Sort\n";
    cout << "3) FileSystem Simulation (storage)\n";
    cout << "4) Generate Resume (text file)\n";
    cout << "5) Save & Exit\n";
    cout << "Choose option: ";
    int opt; if (!(cin >> opt)) { cin.clear(); cin.ignore(10000,'\n'); return -1; }
    cin.ignore(10000,'\n');
    return opt;
}

int main() {
    Database db;
    FileSystemSim fsim;

    cout << "Welcome to ProjectHub CLI\n";
    cout << "Note: Data will be saved in 'data/' folder. Storage files in 'storage/'. Resumes in 'resumes/'.\n";
    cout << "Admin password (default) : admin123\n";

    bool running = true;
    while (running) {
        int opt = mainMenu();
        if (opt == -1) { cout << "Invalid input\n"; continue; }
        if (opt == 1) {
            cout << "\n-- Students Menu --\n1) Add Student\n2) List Students\n3) Delete Student\n4) Add Certificate to Student\nChoice: ";
            int c; if (!(cin >> c)) { cin.clear(); cin.ignore(10000,'\n'); continue; }
            cin.ignore(10000,'\n');
            if (c==1) {
                string name,email;
                cout << "Name: "; getline(cin, name);
                cout << "Email: "; getline(cin, email);
                Student s = db.addStudent(name,email);
                cout << "Added student ID: " << s.id << "\n";
            } else if (c==2) {
                auto students = db.listStudents();
                if (students.empty()) cout << "No students\n";
                for (auto &s: students) showStudent(s);
            } else if (c==3) {
                int id; cout << "Student ID to delete: "; cin >> id; cin.ignore(10000,'\n');
                if (db.removeStudent(id)) cout << "Deleted\n"; else cout << "Not found\n";
            } else if (c==4) {
                int id; string cert;
                cout << "Student ID: "; cin >> id; cin.ignore(10000,'\n');
                cout << "Certificate name: "; getline(cin, cert);
                try { db.addCertificateToStudent(id, cert); cout << "Added\n"; }
                catch (exception &e) { cout << "Error: " << e.what() << "\n"; }
            } else cout << "Invalid\n";
            pause();
        }
        else if (opt == 2) {
            cout << "\n-- Projects Menu --\n1) Add Project\n2) List Projects\n3) Delete Project\n4) Search by Title\n5) Sort Projects\nChoice: ";
            int c; if (!(cin>>c)) { cin.clear(); cin.ignore(10000,'\n'); continue; }
            cin.ignore(10000,'\n');
            if (c==1) {
                string title, desc, tagsline; int owner;
                cout << "Title: "; getline(cin, title);
                cout << "Description: "; getline(cin, desc);
                cout << "Owner Student ID: "; cin >> owner; cin.ignore(10000,'\n');
                cout << "Tags (comma separated): "; getline(cin, tagsline);
                vector<string> tags;
                {
                    string tmp; for (char ch: tagsline) if (ch==',') ch=';'; tmp.push_back(0); // not used
                    if (!tagsline.empty()) {
                        // split by comma or semicolon
                        vector<string> parts;
                        string cur;
                        for (char ch: tagsline) {
                            if (ch==',') { parts.push_back(cur); cur.clear(); }
                            else cur.push_back(ch);
                        }
                        if (!cur.empty()) parts.push_back(cur);
                        for (auto &p: parts) {
                            string t=p;
                            // trim
                            while(!t.empty() && isspace((unsigned char)t.front())) t.erase(t.begin());
                            while(!t.empty() && isspace((unsigned char)t.back())) t.pop_back();
                            if (!t.empty()) tags.push_back(t);
                        }
                    }
                }
                try {
                    Project p = db.addProject(title, desc, owner, tags);
                    cout << "Added project id: " << p.id << "\n";
                } catch (exception &e) { cout << "Error: " << e.what() << "\n"; }
            }
            else if (c==2) {
                auto ps = db.listProjects();
                if (ps.empty()) cout << "No projects\n";
                for (auto &p: ps) showProject(p);
            }
            else if (c==3) {
                int id; cout << "Project ID to delete: "; cin >> id; cin.ignore(10000,'\n');
                if (db.removeProject(id)) cout << "Deleted\n"; else cout << "Not found\n";
            }
            else if (c==4) {
                string q; cout << "Search term (title): "; getline(cin, q);
                auto res = db.searchProjectsByTitle(q);
                if (res.empty()) cout << "No results\n";
                for (auto &p: res) showProject(p);
            }
            else if (c==5) {
                cout << "Sort projects by:\n1) std::sort by title (fast)\n2) bubble sort by title (demo)\nChoice: ";
                int s; if (!(cin>>s)) { cin.clear(); cin.ignore(10000,'\n'); continue; }
                cin.ignore(10000,'\n');
                auto ps = db.listProjects();
                if (s==1) {
                    sort(ps.begin(), ps.end(), cmpTitleAsc);
                    cout << "Sorted (std::sort):\n";
                } else {
                    bubbleSortProjectsByTitle(ps);
                    cout << "Sorted (bubble):\n";
                }
                for (auto &p: ps) showProject(p);
            }
            else cout << "Invalid\n";
            pause();
        }
        else if (opt == 3) {
            cout << "\n-- Storage Simulation --\n1) Create file\n2) Read file\n3) Delete file\n4) List files\nChoice: ";
            int c; if (!(cin>>c)) { cin.clear(); cin.ignore(10000,'\n'); continue; }
            cin.ignore(10000,'\n');
            if (c==1) {
                string fname, content;
                cout << "Filename: "; getline(cin, fname);
                cout << "Content (single line): "; getline(cin, content);
                if (fsim.createFile(fname, content)) cout << "File created in storage/\n"; else cout << "Failed\n";
            } else if (c==2) {
                string fname; cout << "Filename to read: "; getline(cin, fname);
                try { cout << fsim.readFile(fname) << "\n"; }
                catch (exception &e) { cout << "Error: " << e.what() << "\n"; }
            } else if (c==3) {
                string fname; cout << "Filename to delete: "; getline(cin, fname);
                if (fsim.deleteFile(fname)) cout << "Deleted\n"; else cout << "Not found\n";
            } else if (c==4) {
                auto list = fsim.listFiles();
                if (list.empty()) cout << "No files\n";
                for (auto &f: list) cout << " - " << f << "\n";
            } else cout << "Invalid\n";
            pause();
        }
        else if (opt == 4) {
            int sid; cout << "Student ID to generate resume for: "; cin >> sid; cin.ignore(10000,'\n');
            generateResumeForStudent(db, sid);
            pause();
        }
        else if (opt == 5) {
            cout << "Saving all data and exiting...\n";
            db.saveAll();
            running = false;
        }
        else {
            cout << "Invalid option\n";
        }
    }

    return 0;
}


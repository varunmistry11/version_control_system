#include <iostream>
#include <filesystem>
#include <fstream>
#include <openssl/sha.h>
//#include <iomanip>
#include <sstream>
#include <ctime>
#include <zlib.h>
#include <vector>

// g++ -std=c++20 mygit.cpp -o mygit -lssl -lcrypto -lz

using namespace std;

const string userName = "Varun Mistry";
const string userEmail = "varun.mistry@students.iiit.ac.in";

class VersionControlSystem {
public:
    void init();
    void hashObject(const string &filename, bool write = false);
    void catFile(const string &flag, const string &sha);
    void writeTree();
    void lsTree(const string &treeSha, bool nameOnly = false);
    void addFile(const string &filename);
    void commit(const string &message);
    void log();
    void checkout(const string &commitSha);

private:
    string calculateSHA1(const string &data);
    string writeBlob(const string &filePath);
    string compressContent(const string &data);
    string decompressContent(const string &filePath);
    string buildTreeObject(const filesystem::path &dirPath);
    void addToIndex(const string &filePath, const string &sha);
    void rebuildIndex();
    string addDirectory(const filesystem::path &dirPath);
    string getCurrentCommitSHA();
    void clearWorkingDirectory();
    void restoreTree(const string &treeSHA, const filesystem::path &directory);
    string formatTimestamp(const string &timestamp);
};

// Implementation of methods

void VersionControlSystem::init() {
    // Define paths for the .mygit structure
    filesystem::path repoPath = ".mygit";
    filesystem::path objectsPath = repoPath / "objects";
    filesystem::path refsPath = repoPath / "refs";

    try {
        // Check if the .mygit directory already exists
        if (filesystem::exists(repoPath)) {
            cerr << "Repository already initialized.\n";
            return;
        }

        // Create the .mygit structure
        filesystem::create_directory(repoPath);
        filesystem::create_directory(objectsPath);
        filesystem::create_directory(refsPath);

        // Create HEAD file in .mygit for tracking current branch
        ofstream headFile(repoPath / "HEAD");
        headFile << "ref: refs/heads/main";  // Set main as the default branch
        headFile.close();

        cout << "Initialized empty mygit repository in .mygit directory.\n";
    } catch (const filesystem::filesystem_error &e) {
        cerr << "Error initializing repository: " << e.what() << '\n';
    }
}

string VersionControlSystem::calculateSHA1(const string &data) {
    unsigned char hash[SHA_DIGEST_LENGTH];
    SHA1(reinterpret_cast<const unsigned char*>(data.c_str()), data.size(), hash);
    stringstream ss;
    for (int i = 0; i < SHA_DIGEST_LENGTH; ++i) {
        ss << hex << setw(2) << setfill('0') << (int)hash[i];
    }
    return ss.str();
}

// Compress content using zlib and return the compressed string
string VersionControlSystem::compressContent(const string &data) {
    uLongf compressedSize = compressBound(data.size());
    string compressedData(compressedSize, '\0');

    if (compress(reinterpret_cast<Bytef*>(&compressedData[0]), &compressedSize,
                 reinterpret_cast<const Bytef*>(data.c_str()), data.size()) != Z_OK) {
        throw runtime_error("Error compressing data.");
    }
    compressedData.resize(compressedSize);
    return compressedData;
}

// Helper function to decompress content from a file
string VersionControlSystem::decompressContent(const string &filePath) {
    // Read the compressed data from the file
    ifstream file(filePath, ios::binary | ios::ate);
    if (!file) {
        throw runtime_error("Could not open file for decompression.");
    }
    streamsize compressedSize = file.tellg();
    file.seekg(0, ios::beg);

    string compressedData(compressedSize, '\0');
    if (!file.read(&compressedData[0], compressedSize)) {
        throw runtime_error("Error reading compressed file content.");
    }

    // Decompress data with zlib
    uLongf decompressedSize = compressedSize * 4; // Initial buffer size guess
    string decompressedData(decompressedSize, '\0');
    int result = uncompress(reinterpret_cast<Bytef*>(&decompressedData[0]), &decompressedSize,
                            reinterpret_cast<const Bytef*>(compressedData.c_str()), compressedSize);
    while (result == Z_BUF_ERROR) {
        decompressedSize *= 2;
        decompressedData.resize(decompressedSize);
        result = uncompress(reinterpret_cast<Bytef*>(&decompressedData[0]), &decompressedSize,
                            reinterpret_cast<const Bytef*>(compressedData.c_str()), compressedSize);
    }
    if (result != Z_OK) {
        throw runtime_error("Decompression failed.");
    }
    decompressedData.resize(decompressedSize);
    return decompressedData;
}

// Function to execute the hash-object command
void VersionControlSystem::hashObject(const string &filename, bool write) {
    // Read the file content
    ifstream file(filename, ios::binary);
    if (!file) {
        cerr << "[ERROR] Could not open file " << filename << "\n";
        return;
    }
    stringstream buffer;
    buffer << file.rdbuf();
    string content = buffer.str();
    file.close();

    // Create the header
    string header = "blob " + to_string(content.size()) + '\0';
    string store = header + content;

    // Calculate the SHA-1 hash of the header + content
    string sha = calculateSHA1(store);

    // Output the SHA-1 hash
    cout << "SHA-1: " << sha << "\n";

    // Write the blob if -w option is specified
    if (write) {
        // Compress the content
        string compressedContent = compressContent(store);

        // Write the compressed content to the .mygit/objects directory
        string dirPath = ".mygit/objects/" + sha.substr(0, 2);
        filesystem::create_directories(dirPath);
        string filePath = dirPath + "/" + sha.substr(2);

        ofstream outFile(filePath, ios::binary);

        if (outFile) {
            outFile.write(compressedContent.c_str(), compressedContent.size());
            outFile.close();
            cout << "Blob written to " << filePath << "\n";
        } else {
            cerr << "[ERROR] Could not write blob to " << filePath << "\n";
        }
    }
}

// Function to execute the cat-file command
void VersionControlSystem::catFile(const string &flag, const string &sha) {
    // Locate the object in .mygit/objects directory
    string dirPath = ".mygit/objects/" + sha.substr(0, 2);
    string filePath = dirPath + "/" + sha.substr(2);

    if (!filesystem::exists(filePath)) {
        cerr << "[ERROR] Object not found.\n";
        return;
    }

    try {
        // Decompress the content
        string decompressedContent = decompressContent(filePath);

        // Separate the header and the actual content
        string header = decompressedContent.substr(0, decompressedContent.find('\0'));
        string content = decompressedContent.substr(decompressedContent.find('\0') + 1);

        // Parse the header (header format: "blob <size>\0")
        istringstream headerStream(header);
        string type;
        size_t size;
        headerStream >> type >> size;

        // Process based on the flag
        if (flag == "-p") {
            // Print the actual content
            cout << content << "\n";
        } else if (flag == "-s") {
            // Display the size of the object
            cout << "Size: " << size << " bytes\n";
        } else if (flag == "-t") {
            // Display the type of the object
            cout << "Type: " << type << "\n";
        } else {
            cerr << "[ERROR] Invalid flag. Use -p, -s, or -t.\n";
        }
    } catch (const runtime_error &e) {
        cerr << "[ERROR] " << e.what() << "\n";
    }
}

// Function to write a file as a blob and return its SHA-1 hash
string VersionControlSystem::writeBlob(const string &filePath) {
    ifstream file(filePath, ios::binary);
    if (!file) {
        throw runtime_error("Could not open file: " + filePath);
    }

    stringstream buffer;
    buffer << file.rdbuf();
    string content = buffer.str();
    file.close();

    string header = "blob " + to_string(content.size()) + '\0';
    string store = header + content;
    string sha = calculateSHA1(store);

    string compressedContent = compressContent(store);
    string dirPath = ".mygit/objects/" + sha.substr(0, 2);
    filesystem::create_directories(dirPath);
    string filePathHash = dirPath + "/" + sha.substr(2);

    ofstream outFile(filePathHash, ios::binary);
    outFile.write(compressedContent.c_str(), compressedContent.size());
    outFile.close();

    return sha;
}

// Recursive function to build a tree object and return its SHA-1 hash
string VersionControlSystem::buildTreeObject(const filesystem::path &dirPath) {
    stringstream treeContent;

    for (const auto &entry : filesystem::directory_iterator(dirPath)) {
        string entryName = entry.path().filename().string();

        if (entryName.compare(".mygit") == 0) {
            continue;
        }

        if (entry.is_directory()) {
            // Recursively build tree object for subdirectories
            string treeSHA = buildTreeObject(entry.path());
            treeContent << "040000 tree " << treeSHA << " " << entryName << '\n';
        } else if (entry.is_regular_file()) {
            // Write file as a blob and get its SHA-1
            string blobSHA = writeBlob(entry.path().string());
            treeContent << "100644 blob " << blobSHA << " " << entryName << '\n';
        }
    }

    // Create a header indicating this is a tree object
    string treeData = "tree " + to_string(treeContent.str().size()) + '\0' + treeContent.str();
    string treeSHA = calculateSHA1(treeData);

    string compressedContent = compressContent(treeData);
    string dirPathSHA = ".mygit/objects/" + treeSHA.substr(0, 2);
    filesystem::create_directories(dirPathSHA);
    string filePath = dirPathSHA + "/" + treeSHA.substr(2);

    ofstream outFile(filePath, ios::binary);
    outFile.write(compressedContent.c_str(), compressedContent.size());
    outFile.close();

    return treeSHA;
}

// Function to execute the write-tree command
void VersionControlSystem::writeTree() {
    try {
        string treeSHA = buildTreeObject(".");
        cout << "Tree SHA-1: " << treeSHA << "\n";
    } catch (const runtime_error &e) {
        cerr << "[ERROR] " << e.what() << "\n";
    }
}

// Function to execute the ls-tree command
void VersionControlSystem::lsTree(const string &treeSha, bool nameOnly) {
    // Locate the tree object file
    string dirPath = ".mygit/objects/" + treeSha.substr(0, 2);
    string filePath = dirPath + "/" + treeSha.substr(2);

    if (!filesystem::exists(filePath)) {
        cerr << "[ERROR] Tree object not found.\n";
        return;
    }

    try {
        // Decompress the tree object content
        string decompressedContent = decompressContent(filePath);

        // Separate header and actual tree entries content
        string header = decompressedContent.substr(0, decompressedContent.find('\0'));
        string content = decompressedContent.substr(decompressedContent.find('\0') + 1);

        // Parse and display each entry in the tree object
        istringstream contentStream(content);
        while (contentStream) {
            string mode, type, sha, name;

            // Read mode
            getline(contentStream, mode, ' ');
            if (mode.empty()) break;

            // Read type (blob or tree), SHA, and name
            getline(contentStream, type, ' ');
            getline(contentStream, sha, ' ');
            getline(contentStream, name, '\n');

            if (nameOnly) {
                // Only display names and add '/' at the end of directory names
                if (type.compare("tree") == 0) {
                    cout << name << "/\n";
                } else {
                    cout << name << "\n";
                }
            } else {
                // Display detailed information
                cout << mode << " " << type << " " << sha << " " << name << "\n";
            }
        }
    } catch (const runtime_error &e) {
        cerr << "[ERROR] " << e.what() << "\n";
    }
}

// Helper function to add or update an entry in the index file
void VersionControlSystem::addToIndex(const string &filePath, const string &sha) {
    string indexPath = ".mygit/index";
    vector<pair<string, string>> entries;  // To store existing entries
    bool entryExists = false;

    // Load existing entries from the index
    ifstream indexFileIn(indexPath);
    string line;
    while (getline(indexFileIn, line)) {
        istringstream lineStream(line);
        string existingSHA, existingPath;
        lineStream >> existingSHA >> existingPath;

        if (existingPath == filePath) {
            // Replace the existing entry with the new SHA
            entries.push_back({sha, filePath});
            entryExists = true;
        } else {
            // Retain existing entry if it doesn't match the path
            entries.push_back({existingSHA, existingPath});
        }
    }
    indexFileIn.close();

    // If entry was not found, add it as a new entry
    if (!entryExists) {
        entries.push_back({sha, filePath});
    }

    // Write back updated entries to the index file
    ofstream indexFileOut(indexPath, ios::trunc);
    if (!indexFileOut) {
        cerr << "[ERROR] Could not open index file for writing.\n";
        return;
    }

    for (const auto &entry : entries) {
        indexFileOut << entry.first << " " << entry.second << "\n";
    }
    indexFileOut.close();
}

// Helper function to rebuild the index by removing entries for deleted files or directories
void VersionControlSystem::rebuildIndex() {
    string indexPath = ".mygit/index";
    vector<pair<string, string>> updatedEntries;

    // Read existing entries from index
    ifstream indexFileIn(indexPath);
    string line;
    while (getline(indexFileIn, line)) {
        istringstream lineStream(line);
        string sha, path;
        lineStream >> sha >> path;

        // Check if the file or directory still exists
        if (filesystem::exists(path)) {
            updatedEntries.push_back({sha, path});  // Keep it if it exists
        }
    }
    indexFileIn.close();

    // Write back only the existing entries
    ofstream indexFileOut(indexPath, ios::trunc);
    if (!indexFileOut) {
        cerr << "[ERROR] Could not open index file for writing.\n";
        return;
    }
    for (const auto &entry : updatedEntries) {
        indexFileOut << entry.first << " " << entry.second << "\n";
    }
    indexFileOut.close();
}

// Function to recursively add a directory and its contents
string VersionControlSystem::addDirectory(const filesystem::path &dirPath) {
    stringstream treeContent;

    for (const auto &entry : filesystem::directory_iterator(dirPath)) {
        string entryName = entry.path().filename().string();

        // Skip the .mygit directory
        if (entryName == ".mygit") {
            continue;
        }

        if (entry.is_directory()) {
            // Recursively create tree objects for subdirectories
            string treeSHA = addDirectory(entry.path());
            treeContent << "040000 tree " << treeSHA << " " << entryName << '\n';
        } else if (entry.is_regular_file()) {
            // Write file as a blob and get its SHA-1
            string blobSHA = writeBlob(entry.path().string());
            treeContent << "100644 blob " << blobSHA << " " << entryName << '\n';
        }
    }

    // Create the current directory's tree object and return its SHA-1
    string treeData = "tree " + to_string(treeContent.str().size()) + '\0' + treeContent.str();
    string treeSHA = calculateSHA1(treeData);

    string compressedContent = compressContent(treeData);
    string dirPathSHA = ".mygit/objects/" + treeSHA.substr(0, 2);
    filesystem::create_directories(dirPathSHA);
    string filePath = dirPathSHA + "/" + treeSHA.substr(2);

    ofstream outFile(filePath, ios::binary);
    outFile.write(compressedContent.c_str(), compressedContent.size());
    outFile.close();

    return treeSHA;
}

// Function to execute the add command
void VersionControlSystem::addFile(const string &path) {
    rebuildIndex();
    filesystem::path filePath(path);

    if (filesystem::is_directory(filePath)) {
        // Add the directory and all its contents, creating tree objects recursively
        string treeSHA = addDirectory(filePath);
        addToIndex(filePath.string(), treeSHA);
        cout << "Added directory " << filePath.string() << " with tree SHA-1: " << treeSHA << "\n";
    } else if (filesystem::is_regular_file(filePath)) {
        // Create a blob for the file
        string blobSHA = writeBlob(filePath);
        //addToIndex(path, blobSHA);
        cout << "Added file " << path << " with blob SHA-1: " << blobSHA << "\n";

        if (filePath.has_parent_path()) {
            // Recursively create tree objects up to the current directory
            filesystem::path parentDir = filePath.parent_path();
            string currentSHA = blobSHA;
            string currentFileName = filePath.filename().string();

            while (parentDir != "." && filesystem::exists(parentDir)) {
                // Build a tree object for the current level with only the immediate child entry
                stringstream treeContent;
                
                // For each directory level, add only the last processed item (file or directory)
                if (filesystem::is_directory(filePath)) {
                    treeContent << "040000 tree " << currentSHA << " " << currentFileName << '\n';
                } else {
                    treeContent << "100644 blob " << currentSHA << " " << currentFileName << '\n';
                }

                string treeData = "tree " + to_string(treeContent.str().size()) + '\0' + treeContent.str();
                string treeSHA = calculateSHA1(treeData);

                string compressedContent = compressContent(treeData);
                string dirPathSHA = ".mygit/objects/" + treeSHA.substr(0, 2);
                filesystem::create_directories(dirPathSHA);
                string treeObjPath = dirPathSHA + "/" + treeSHA.substr(2);

                ofstream outFile(treeObjPath, ios::binary);
                outFile.write(compressedContent.c_str(), compressedContent.size());
                outFile.close();

                cout << "Created tree object for directory " << parentDir.string() << " with SHA-1: " << treeSHA << "\n";

                // Update the current SHA and name to be the newly created tree object
                currentSHA = treeSHA;
                currentFileName = parentDir.filename().string();
                filePath = parentDir;
                parentDir = parentDir.parent_path();
            }
            // Add only the topmost directory to the index
            addToIndex(currentFileName, currentSHA);
        } else {
            addToIndex(path, blobSHA);
        }
    } else {
        cerr << "[ERROR] " << path << " is not a valid file or directory.\n";
    }
}

void VersionControlSystem::commit(const string &message) {
    // Load the index file to get staged changes
    ifstream indexFile(".mygit/index");
    if (!indexFile) {
        cerr << "[ERROR] Index file does not exist. Use add command before commit\n";
        return;
    }

    // Read the SHA-1s and file paths from the index
    vector<pair<string, string>> stagedFiles;
    string line;
    while (getline(indexFile, line)) {
        string sha = line.substr(0, line.find(' '));
        string filePath = line.substr(line.find(' ') + 1);
        stagedFiles.push_back({sha, filePath});
    }
    indexFile.close();

    // Build the tree object using only staged files
    string treeContent;
    for (const auto &entry : stagedFiles) {
        const string &sha = entry.first;
        const string &filePath = entry.second;

        // Read the object header to determine if it is a blob or a tree
        string objectPath = ".mygit/objects/" + sha.substr(0, 2) + "/" + sha.substr(2);
        ifstream objectFile(objectPath, ios::binary);
        if (!objectFile) {
            cerr << "[ERROR] Object file not found for SHA: " << sha << "\n";
            continue;
        }

        // Decompress and read the object data
        string decompressedData = decompressContent(objectPath);
        objectFile.close();

        // Parse the header (header format: "blob <size>\0")
        string header = decompressedData.substr(0, decompressedData.find('\0'));
        istringstream headerStream(header);
        string type;
        size_t size;
        headerStream >> type >> size;

        string fileName = filesystem::path(filePath).filename().string();

        if (type.compare("blob") == 0) {
            treeContent += "100644 blob " + sha + " " + fileName + '\n';
        } else if (type.compare("tree") == 0) {
            treeContent += "040000 tree " + sha + " " + fileName + '\n';
        } else {
            cerr << "[ERROR] Unknown object type for SHA: " << sha << "\n";
            continue;
        }
    }
    
    // Create a header indicating this is a tree object
    string treeData = "tree " + to_string(treeContent.size()) + '\0' + treeContent;
    string treeSHA = calculateSHA1(treeData);

    // Write the tree object to the objects directory
    string compressedTreeContent = compressContent(treeData);
    string treeDirPath = ".mygit/objects/" + treeSHA.substr(0, 2);
    filesystem::create_directories(treeDirPath);
    string treeFilePath = treeDirPath + "/" + treeSHA.substr(2);

    ofstream treeOutFile(treeFilePath, ios::binary);
    treeOutFile.write(compressedTreeContent.c_str(), compressedTreeContent.size());
    treeOutFile.close();

    // Get the parent commit SHA if it exists
    string parentSHA;
    ifstream headFile(".mygit/HEAD");
    if (headFile) {
        string headRef;
        getline(headFile, headRef);
        if (headRef.starts_with("ref: ")) {
            string branchRef = headRef.substr(5);
            ifstream branchFile(".mygit/" + branchRef);
            if (branchFile) {
                getline(branchFile, parentSHA);
            }
        }
        headFile.close();
    }

    // Create the commit object
    string commitContent = "";
    commitContent += "tree " + treeSHA + '\n';
    commitContent += (parentSHA.empty() ? "" : "parent " + parentSHA + '\n');
    commitContent += "author " + userName + " " + userEmail + " " + to_string(time(nullptr)) + '\n';
    commitContent += "message " + message + '\n';
    
    // Create a header indicating this is a commit object
    string commitData = "commit " + to_string(commitContent.size()) + '\0' + commitContent;
    string commitSHA = calculateSHA1(commitData);

    string compressedContent = compressContent(commitData);
    string dirPathSHA = ".mygit/objects/" + commitSHA.substr(0, 2);
    filesystem::create_directories(dirPathSHA);
    string filePath = dirPathSHA + "/" + commitSHA.substr(2);

    ofstream outFile(filePath, ios::binary);
    outFile.write(compressedContent.c_str(), compressedContent.size());
    outFile.close();

    // Ensure the refs/heads directory exists
    string refsDirPath = ".mygit/refs/heads";
    filesystem::create_directories(refsDirPath);

    // Update the HEAD to point to the new commit
    ofstream branchFile(refsDirPath + "/main");
    branchFile << commitSHA << "\n";
    branchFile.close();

    // Write the commit SHA to the log file for tracking
    filesystem::create_directories(".mygit/logs");
    ofstream logFile(".mygit/logs/main", ios::app);
    logFile << commitSHA << "\n";
    logFile.close();

    cout << "Committed with SHA-1: " << commitSHA << "\n";
}

// Helper function to retrieve the current commit SHA-1 from HEAD
string VersionControlSystem::getCurrentCommitSHA() {
    ifstream headFile(".mygit/HEAD");
    if (!headFile) {
        throw runtime_error("Error: HEAD file not found.");
    }

    string headRef;
    getline(headFile, headRef);
    headFile.close();

    if (headRef.starts_with("ref: ")) {
        string branchRef = headRef.substr(5); // Get the branch reference, e.g., "refs/heads/main"
        ifstream branchFile(".mygit/" + branchRef);
        if (!branchFile) {
            throw runtime_error("Error: Branch reference file not found.");
        }
        string commitSHA;
        getline(branchFile, commitSHA);
        return commitSHA;
    }

    return headRef; 
}

// Helper function to format the timestamp into a readable date string
string VersionControlSystem::formatTimestamp(const string &timestamp) {
    try {
        // Convert the string timestamp to a time_t (Unix timestamp)
        time_t rawTime = stoll(timestamp);
        struct tm *timeInfo = localtime(&rawTime);

        // Format the time as "Fri May 22 18:09:34 2009 -0700"
        char buffer[80];
        strftime(buffer, sizeof(buffer), "%a %b %d %H:%M:%S %Y %z", timeInfo);
        return string(buffer);
    } catch (const invalid_argument&) {
        return "Invalid timestamp";
    } catch (const out_of_range&) {
        return "Timestamp out of range";
    }
}

// Function to execute the log command
void VersionControlSystem::log() {
    try {
        string currentHeadSHA = getCurrentCommitSHA();

        // Read all commit SHAs from the log file
        vector<string> commitSHAs;
        ifstream logFile(".mygit/logs/main");
        string sha;
        while (getline(logFile, sha)) {
            commitSHAs.push_back(sha);
        }
        logFile.close();

        for (int i = commitSHAs.size() - 1; i >= 0; i--) {
            string commitSHA = commitSHAs[i];

            // Locate the commit object in .mygit/objects directory
            string dirPath = ".mygit/objects/" + commitSHA.substr(0, 2);
            string filePath = dirPath + "/" + commitSHA.substr(2);

            if (!filesystem::exists(filePath)) {
                cerr << "[ERROR] Commit object not found for SHA: " << commitSHA << "\n";
                return;
            }

            // Decompress the commit object
            string decompressedContent = decompressContent(filePath);
            // Separate the header and the actual content
            string header = decompressedContent.substr(0, decompressedContent.find('\0'));
            string content = decompressedContent.substr(decompressedContent.find('\0') + 1);

            // Parse commit data
            istringstream contentStream(content);
            string line;
            string parentSHA;
            string authorInfo;
            string timestamp;
            string message;

            while (getline(contentStream, line) && !line.empty()) {
                if (line.starts_with("parent ")) {
                    parentSHA = line.substr(7); // Get the SHA-1 of the parent commit
                } else if (line.starts_with("author ")) {
                    // Extract author info 
                    //authorInfo = line.substr(7);
                    
                    istringstream authorStream(line.substr(7));
                    string authorFirstName, authorLastName, authorEmail;
                    authorStream >> authorFirstName >> authorLastName >> authorEmail >> timestamp;
                    authorInfo = authorFirstName + " " + authorLastName + " " + authorEmail;
                } else if (line.starts_with("tree ")) {
                    continue; // Skip tree reference
                } else if (line.starts_with("message ")) {
                    message = line.substr(8);
                }
            }

            // Read the commit message (remaining part of decompressed content)
            getline(contentStream, message, '\n');

            // Display commit details
            cout << "Commit: " << commitSHA;
            if (commitSHA.compare(currentHeadSHA) == 0) {
                cout << " (HEAD -> main)\n";
            } else {
                cout << "\n";
            }
            cout << "Author: " << authorInfo << "\n";
            cout << "Date:   " << formatTimestamp(timestamp) << '\n';
            cout << "Message: " << message << "\n\n";
        }
    } catch (const runtime_error &e) {
        cerr << "[ERROR] " << e.what() << "\n";
    }
}

// Function to clear the current working directory except for the .mygit directory
void VersionControlSystem::clearWorkingDirectory() {
    for (const auto &entry : filesystem::directory_iterator(".")) {
        if (entry.path().filename() != ".mygit") {
            filesystem::remove_all(entry);
        }
    }
}

// Helper function to recursively restore a tree object into the working directory
void VersionControlSystem::restoreTree(const string &treeSHA, const filesystem::path &directory) {
    string dirPath = ".mygit/objects/" + treeSHA.substr(0, 2);
    string filePath = dirPath + "/" + treeSHA.substr(2);

    // Decompress the tree object
    string decompressedContent = decompressContent(filePath);
    // Separate the header and the actual content
    string header = decompressedContent.substr(0, decompressedContent.find('\0'));
    string content = decompressedContent.substr(decompressedContent.find('\0') + 1);

    // Parse tree entries
    istringstream contentStream(content);
    string mode, type, sha, name;
    string line;

    while (getline(contentStream, line)) {
        istringstream lineStream(line);
        lineStream >> mode >> type >> sha >> name;
        filesystem::path entryPath = directory / name;
        
        if (type == "blob") {
            // Restore file from blob object
            string blobPath = ".mygit/objects/" + sha.substr(0, 2) + "/" + sha.substr(2);
            string fileDecompressed = decompressContent(blobPath);
            string fileHeader = fileDecompressed.substr(0, fileDecompressed.find('\0'));
            string fileContent = fileDecompressed.substr(fileDecompressed.find('\0') + 1);
            ofstream outFile(entryPath, ios::binary);
            outFile << fileContent;
            outFile.close();
        } else if (type == "tree") {
            // Recursively restore directory from tree object
            filesystem::create_directory(entryPath);
            restoreTree(sha, entryPath);
        }
    }
}

// Function to execute the checkout command
void VersionControlSystem::checkout(const string &commitSHA) {
    // Locate the commit object in .mygit/objects directory
    string dirPath = ".mygit/objects/" + commitSHA.substr(0, 2);
    string filePath = dirPath + "/" + commitSHA.substr(2);

    if (!filesystem::exists(filePath)) {
        cerr << "[ERROR] Commit object not found.\n";
        return;
    }

    // Decompress the commit object
    string decompressedContent = decompressContent(filePath);
    // Separate the header and the actual content
    string header = decompressedContent.substr(0, decompressedContent.find('\0'));
    string content = decompressedContent.substr(decompressedContent.find('\0') + 1);


    // Parse the commit object to get the tree SHA
    istringstream contentStream(content);
    string line, treeSHA;
    while (getline(contentStream, line)) {
        if (line.starts_with("tree ")) {
            treeSHA = line.substr(5); // Extract the tree SHA-1
            break;
        }
    }

    if (treeSHA.empty()) {
        cerr << "[ERROR] Tree object not found in commit.\n";
        return;
    }

    // Clear the current working directory except for the .mygit directory
    clearWorkingDirectory();

    // Restore files and directories from the tree object
    restoreTree(treeSHA, ".");

    // Update HEAD to point to this commit SHA
    ofstream headFile(".mygit/HEAD");
    if (headFile) {
        headFile << commitSHA;
        headFile.close();
        cout << "Checked out commit " << commitSHA << "\n";
    } else {
        cerr << "[ERROR] Could not update HEAD file.\n";
    }
}

int main (int argc, char *argv[]) {
    if (argc < 2) {
        cerr << "[ERROR] Command not supported.\n";
        return 1;
    }

    VersionControlSystem mygit;
    string command = argv[1];

    if (command.compare("init") == 0) {
        if (argc != 2) {
            cerr << "[ERROR] Invalid command. Usage: ./mygit init.\n";
        } else {
            mygit.init();
        }
    } else if (command.compare("hash-object") == 0) {
        if (argc < 3) {
            cerr << "[ERROR] Invalid command. Usage: ./mygit hash-object [-w] <file_name>.\n";
        } else {
            bool writeFlag = (argc == 4 && string(argv[2]).compare("-w") == 0);
            string fileName = argv[argc - 1];
            mygit.hashObject(fileName, writeFlag);
        }
    } else if (command.compare("cat-file") == 0) {
        if (argc != 4) {
            cerr << "[ERROR] Invalid command. Usage: ./mygit cat-file <flag> <object_sha>.\n";
        } else {
            string flag = argv[2];
            string sha = argv[3];
            mygit.catFile(flag, sha);
        }
    } else if (command.compare("write-tree") == 0) {
        if (argc != 2) {
            cerr << "[ERROR] Invalid command. Usage: ./mygit write-tree.\n";
        } else {
            mygit.writeTree();
        }
    } else if (command.compare("ls-tree") == 0) {
        if (argc != 3 && argc != 4) {
            cerr << "[ERROR] Invalid command. Usage: ./mygit ls-tree [--name-only] <tree_sha>\n";
        } else {
            bool nameOnly = (argc == 4 && string(argv[2]).compare("--name-only") == 0);
            string treeSha = argv[argc - 1];
            mygit.lsTree(treeSha, nameOnly);    
        }
    } else if (command.compare("add") == 0) {
        if (argc < 3) {
            cerr << "[ERROR] Invalid command. Usage: ./mygit add <file_or_directory>\n";
        } else {
            for (int i = 2; i < argc; ++i) {
                if (string(argv[i]).compare(".") == 0) {
                    for (const auto &entry : filesystem::directory_iterator(".")) {
                        string entryName = entry.path().filename().string();
                        if (entryName.compare(".mygit") == 0) {
                            continue;
                        }
                        mygit.addFile(entryName);
                    }
                } else {
                    mygit.addFile(argv[i]);
                }
            }
        }
    } else if (command.compare("commit") == 0) {
        if (argc != 2 && argc != 4) {
            cerr << "[ERROR] Invalid command. Usage: ./mygit commit [-m] <commit message (optional)>\n";
        } else {
            string message;
            if (argc == 4 && string(argv[2]).compare("-m") != 0) {
                cerr << "[ERROR] Incorrect flag. Usage: ./mygit commit [-m] <commit message (optional)>\n";
            } else if (argc == 4 && string(argv[2]).compare("-m") == 0) {
                message = argv[3]; // Use provided message
                mygit.commit(message);
            } else {
                message = "Default commit message"; // Default message if not provided
                mygit.commit(message);
            }
        }
    } else if (command.compare("log") == 0) {
        if (argc != 2) {
            cerr << "[ERROR] Invalid command. Usage: ./mygit log\n";
        } else {
            mygit.log();
        }
    } else if (command.compare("checkout") == 0) {
        if (argc != 3) {
            cerr << "[ERROR] Invalid command. Usage: ./mygit checkout <commit_sha>\n";
        } else {
            string commitSHA = argv[2];
            mygit.checkout(commitSHA);
        }
    } else {
        cerr << "[ERROR] Invalid command.\n";
    }
    return 0;
}
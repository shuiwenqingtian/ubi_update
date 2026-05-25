/**
 * @file ubi_upgrade_example.cpp
 * @brief C++ example demonstrating how to upgrade UBI image to UBI partition
 *        and check if UBI partition is corrupted.
 */

#include <iostream>
#include <fstream>
#include <vector>
#include <string>
#include <cstdint>
#include <cstring>
#include <cerrno>
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <mtd/ubi-user.h>

// Forward declarations
class UBIUpgrader {
public:
    /**
     * @brief Constructor
     * @param ubi_dev_path Path to UBI volume device (e.g., "/dev/ubi0_0")
     */
    explicit UBIUpgrader(const std::string& ubi_dev_path);
    
    ~UBIUpgrader();
    
    /**
     * @brief Open UBI volume device
     * @return true on success, false on failure
     */
    bool openDevice();
    
    /**
     * @brief Close UBI volume device
     */
    void closeDevice();
    
    /**
     * @brief Upgrade UBI partition with an image file
     * @param image_path Path to UBI image file
     * @return true on success, false on failure
     */
    bool upgradeImage(const std::string& image_path);
    
    /**
     * @brief Check if UBI partition is corrupted
     * @return 0 if not corrupted, 1 if corrupted, -1 on error
     */
    int checkCorruption();
    
    /**
     * @brief Get last error message
     * @return Error message string
     */
    std::string getLastError() const { return last_error_; }
    
private:
    std::string ubi_dev_path_;
    int fd_;
    std::string last_error_;
    
    /**
     * @brief Get file size
     * @param file_path Path to file
     * @return File size in bytes, or -1 on error
     */
    off_t getFileSize(const std::string& file_path);
};

UBIUpgrader::UBIUpgrader(const std::string& ubi_dev_path)
    : ubi_dev_path_(ubi_dev_path), fd_(-1) {}

UBIUpgrader::~UBIUpgrader() {
    closeDevice();
}

bool UBIUpgrader::openDevice() {
    if (fd_ >= 0) {
        last_error_ = "Device already opened";
        return false;
    }
    
    fd_ = open(ubi_dev_path_.c_str(), O_RDWR);
    if (fd_ < 0) {
        last_error_ = std::string("Failed to open device: ") + strerror(errno);
        return false;
    }
    
    return true;
}

void UBIUpgrader::closeDevice() {
    if (fd_ >= 0) {
        close(fd_);
        fd_ = -1;
    }
}

off_t UBIUpgrader::getFileSize(const std::string& file_path) {
    struct stat st;
    if (stat(file_path.c_str(), &st) != 0) {
        last_error_ = std::string("Failed to get file size: ") + strerror(errno);
        return -1;
    }
    return st.st_size;
}

bool UBIUpgrader::upgradeImage(const std::string& image_path) {
    if (fd_ < 0) {
        last_error_ = "Device not opened";
        return false;
    }
    
    // Get image size
    off_t image_size = getFileSize(image_path);
    if (image_size < 0) {
        return false;
    }
    
    std::cout << "Starting UBI image upgrade. Image size: " << image_size << " bytes" << std::endl;
    
    // Step 1: Start volume update using ioctl UBI_IOCVOLUP
    int64_t bytes = static_cast<int64_t>(image_size);
    if (ioctl(fd_, UBI_IOCVOLUP, &bytes) < 0) {
        last_error_ = std::string("UBI_IOCVOLUP ioctl failed: ") + strerror(errno);
        return false;
    }
    
    // Step 2: Open image file
    std::ifstream img_file(image_path, std::ios::binary);
    if (!img_file) {
        last_error_ = "Failed to open image file";
        // Note: If we fail here, the volume will be marked as corrupted until next successful update
        return false;
    }
    
    // Step 3: Write the image data to UBI volume
    const size_t buf_size = 4096 * 1024;  // 4MB buffer
    std::vector<char> buffer(buf_size);
    off_t total_written = 0;
    
    while (img_file) {
        img_file.read(buffer.data(), buf_size);
        std::streamsize read_bytes = img_file.gcount();
        
        if (read_bytes <= 0) {
            break;
        }
        
        ssize_t written = write(fd_, buffer.data(), read_bytes);
        if (written != read_bytes) {
            last_error_ = std::string("Failed to write image data: ") + 
                          (written < 0 ? strerror(errno) : "incomplete write");
            return false;
        }
        
        total_written += written;
        std::cout << "\rProgress: " << (total_written * 100 / image_size) << "%" << std::flush;
    }
    
    std::cout << std::endl;
    
    if (total_written != image_size) {
        last_error_ = "Incomplete image transfer";
        return false;
    }
    
    std::cout << "UBI image upgrade completed successfully!" << std::endl;
    return true;
}

int UBIUpgrader::checkCorruption() {
    if (fd_ < 0) {
        last_error_ = "Device not opened";
        return -1;
    }
    
    // First, try to get volume information to check update marker
    // Note: Direct corruption checking from user space is limited
    // For static volumes, the best way is to try to read and verify data
    
    std::cout << "Checking UBI partition health..." << std::endl;
    
    // Try a simple read to check if the volume is accessible
    const size_t test_buf_size = 4096;
    std::vector<char> test_buf(test_buf_size);
    
    ssize_t read_bytes = read(fd_, test_buf.data(), test_buf_size);
    
    if (read_bytes < 0) {
        if (errno == EBADF) {
            // This often indicates the update marker is set (corrupted/incomplete update)
            last_error_ = "Volume is corrupted (update marker set or bad file descriptor)";
            return 1;
        }
        last_error_ = std::string("Read failed: ") + strerror(errno);
        return -1;
    }
    
    std::cout << "UBI partition appears to be healthy." << std::endl;
    return 0;
}

// Print usage information
void printUsage(const char* program_name) {
    std::cout << "Usage: " << program_name << " <command> [options]" << std::endl;
    std::cout << std::endl;
    std::cout << "Commands:" << std::endl;
    std::cout << "  upgrade <ubi_device> <image_file>  - Upgrade UBI partition with image" << std::endl;
    std::cout << "  check <ubi_device>                 - Check if UBI partition is corrupted" << std::endl;
    std::cout << std::endl;
    std::cout << "Example:" << std::endl;
    std::cout << "  " << program_name << " upgrade /dev/ubi0_0 my_ubi_image.bin" << std::endl;
    std::cout << "  " << program_name << " check /dev/ubi0_0" << std::endl;
}

int main(int argc, char* argv[]) {
    if (argc < 3) {
        printUsage(argv[0]);
        return 1;
    }
    
    std::string command = argv[1];
    
    if (command == "upgrade") {
        if (argc < 4) {
            printUsage(argv[0]);
            return 1;
        }
        
        std::string ubi_dev = argv[2];
        std::string image_file = argv[3];
        
        UBIUpgrader upgrader(ubi_dev);
        if (!upgrader.openDevice()) {
            std::cerr << "Error: " << upgrader.getLastError() << std::endl;
            return 1;
        }
        
        if (!upgrader.upgradeImage(image_file)) {
            std::cerr << "Upgrade failed: " << upgrader.getLastError() << std::endl;
            return 1;
        }
        
        std::cout << "Upgrade completed!" << std::endl;
        return 0;
        
    } else if (command == "check") {
        std::string ubi_dev = argv[2];
        
        UBIUpgrader upgrader(ubi_dev);
        if (!upgrader.openDevice()) {
            std::cerr << "Error: " << upgrader.getLastError() << std::endl;
            return 1;
        }
        
        int result = upgrader.checkCorruption();
        if (result < 0) {
            std::cerr << "Check failed: " << upgrader.getLastError() << std::endl;
            return 1;
        }
        
        if (result == 1) {
            std::cout << "UBI partition is corrupted!" << std::endl;
            return 2;
        }
        
        std::cout << "UBI partition is healthy." << std::endl;
        return 0;
        
    } else {
        std::cerr << "Unknown command: " << command << std::endl;
        printUsage(argv[0]);
        return 1;
    }
}

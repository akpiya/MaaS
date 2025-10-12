#ifndef MESH_EXCEPTION_H
#define MESH_EXCEPTION_H

#include <stdexcept>
#include <string>
#include <sstream>

#define THROW_ERROR(msg) throw MeshException(msg, __FILE__, __LINE__)

/**
 * @brief Single global exception type for all unrecoverable errors in the meshing application
 *
 * This exception is thrown when any error occurs during mesh processing, file I/O,
 * or AWS operations. All errors are considered unrecoverable and should be caught
 * at the top level.
 */
class MeshException : public std::runtime_error {
public:
    /**
     * @brief Construct a new MeshException with an error message
     * @param message Description of the error that occurred
     *
     * The explicit keyword prevents implicit type conversions, ensuring that
     * MeshException objects must be explicitly constructed.
     */
    MeshException(const std::string& message, const char* file, int line)
        : std::runtime_error(formatMessage(message, file, line))
        , m_file(file)
        , m_line(line) {}
private:
    const char* m_file ;
    int         m_line;

    static std::string formatMessage(const std::string& msg, const char *file, int line) {
        std::ostringstream oss;
        oss << msg << " [" << file << ":" << line << "]";
        return oss.str();

    }
};

#endif // MESH_EXCEPTION_H

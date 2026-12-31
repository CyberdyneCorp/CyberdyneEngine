// SPDX-License-Identifier: MIT
#include "look_cook.h"

#include <cy/core/memory/system_allocator.h>
#include <cy/rendering/grading/look_file.h>

#include "authored_grade.h"

namespace sample::authored {

using cy::ErrorCode;
using cy::Status;
namespace grading = cy::rendering::grading;

Status files_of_look(const std::string& project, const std::string& look,
                     std::vector<std::string>& out) {
    if (look.empty()) {
        return cy::ok();
    }
    if (!cy::sample::effects::is_look_path(look)) {
        return cy::fail(ErrorCode::InvalidArgument,
                        "a look is a .cygrade or a .cube file inside the project");
    }
    cy::Allocator& allocator = cy::system_allocator(cy::MemoryDomain::Assets);
    const std::string path = project + "/" + look;
    out.push_back(look);
    if (look.ends_with(".cube")) {
        cy::rendering::CubeLut cube(allocator);
        return grading::load_cube(path.c_str(), cube);
    }
    cy::rendering::Look held;
    if (Status read = grading::read_look(path.c_str(), allocator, held); !read) {
        return read;
    }
    if (held.cube[0] != '\0') {
        out.push_back(cy::sample::effects::table_of_look(look, held.cube));
        if (out.back().empty()) {
            return cy::fail(ErrorCode::InvalidArgument,
                            "the .cube that a look names is a file inside the project");
        }
    }
    cy::Array<cy::Vec3> table(allocator);
    return grading::load_look(path.c_str(), allocator, held, table);
}

}  // namespace sample::authored

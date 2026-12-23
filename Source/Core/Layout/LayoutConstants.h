#pragma once

namespace Rml {

// Use a subpixel tolerance for enabling scrollbars so that floating point errors don't cause an unintended scrollbar to appear.
inline constexpr float layout_overflow_tolerance = 0.5f;

} // namespace Rml

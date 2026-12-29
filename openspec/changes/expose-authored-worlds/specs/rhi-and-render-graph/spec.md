## ADDED Requirements

### Requirement: A texture binding declares its dimension

A descriptor set layout SHALL say of each texture binding whether the shader reads it as 1D, 2D, 3D or a cube, 2D unless it says
otherwise. The Metal backend SHALL encode that dimension. The Vulkan, null and Metal backends SHALL refuse a view of another
dimension with a diagnostic that names the binding, whether or not their own API needs the declaration.

#### Scenario: A lookup table on every backend

- **WHEN** a layout declares a 3D binding and a set is given a 3D view for it
- **THEN** the shader SHALL read the table on Vulkan and on Metal

#### Scenario: A declaration left out

- **WHEN** a 3D view is written to a binding that does not declare it
- **THEN** the write SHALL be refused on Vulkan too, and not on a Mac alone

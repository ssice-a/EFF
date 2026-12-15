#pragma once

#include <glm/glm.hpp>

namespace ev {

// Left-handed Y-up camera matching Unity/Endfield world coordinates with Reverse-Z depth [1..0].
class Camera {
public:
    glm::vec3 target{0.0f, 0.5f, 0.0f};
    float distance = 4.0f;
    float yawRadians = 0.55f;
    float pitchRadians = 0.28f;
    float fovYRadians = glm::radians(45.0f);
    float nearPlane = 0.05f;
    float farPlane = 500.0f;

    [[nodiscard]] glm::vec3 position() const;
    [[nodiscard]] glm::mat4 viewRotationMatrix() const;
    [[nodiscard]] glm::mat4 projectionMatrix(float aspect) const;
    [[nodiscard]] glm::mat4 jitteredProjectionMatrix(float aspect, float jitterPxX, float jitterPxY,
                                                   std::uint32_t width, std::uint32_t height) const;
    [[nodiscard]] glm::mat4 cameraRelativeViewProj(float aspect) const;
    [[nodiscard]] glm::mat4 cameraRelativeJitteredViewProj(float aspect, float jitterPxX, float jitterPxY,
                                                           std::uint32_t width, std::uint32_t height) const;

    static void halton23(std::uint32_t index, float& outX, float& outY);

    void orbit(float deltaYaw, float deltaPitch);
    void pan(float deltaX, float deltaY);
    void zoom(float wheelSteps);
    void focusBounds(const glm::vec3& boundsMin, const glm::vec3& boundsMax);
    void snapFront(bool opposite = false);
    void snapRight(bool opposite = false);
    void snapTop(bool opposite = false);
};

} // namespace ev

#include "render/Camera.h"

#include <algorithm>
#include <cmath>

namespace ev {

glm::vec3 Camera::position() const {
    const float cosPitch = std::cos(pitchRadians);
    const glm::vec3 offset(
        distance * cosPitch * std::sin(yawRadians),
        distance * std::sin(pitchRadians),
        -distance * cosPitch * std::cos(yawRadians)
    );
    return target + offset;
}

glm::mat4 Camera::viewRotationMatrix() const {
    const glm::vec3 pos = position();
    const glm::vec3 forward = glm::normalize(target - pos);
    const glm::vec3 worldUp(0.0f, 1.0f, 0.0f);
    const glm::vec3 right = glm::normalize(glm::cross(worldUp, forward));
    const glm::vec3 up = glm::cross(forward, right);

    // Column-major glm::mat4 whose rows are right, up, forward (LH world -> view rotation).
    glm::mat4 m(1.0f);
    m[0][0] = right.x;   m[1][0] = right.y;   m[2][0] = right.z;
    m[0][1] = up.x;      m[1][1] = up.y;      m[2][1] = up.z;
    m[0][2] = forward.x; m[1][2] = forward.y; m[2][2] = forward.z;
    return m;
}

glm::mat4 Camera::projectionMatrix(float aspect) const {
    const float safeAspect = std::max(aspect, 0.01f);
    const float f = 1.0f / std::tan(fovYRadians * 0.5f);
    const float invRange = 1.0f / std::max(farPlane - nearPlane, 1e-4f);

    // Reverse-Z [near=1, far=0] LH projection without Y-flip (Endfield shaders negate clip.y).
    glm::mat4 p(0.0f);
    p[0][0] = f / safeAspect;
    p[1][1] = f;
    p[2][2] = -nearPlane * invRange;
    p[2][3] = 1.0f;
    p[3][2] = farPlane * nearPlane * invRange;
    return p;
}

glm::mat4 Camera::jitteredProjectionMatrix(
    float aspect, float jitterPxX, float jitterPxY, std::uint32_t width, std::uint32_t height) const {
    glm::mat4 p = projectionMatrix(aspect);
    const float w = static_cast<float>(std::max<std::uint32_t>(1u, width));
    const float h = static_cast<float>(std::max<std::uint32_t>(1u, height));
    p[2][0] += (jitterPxX * 2.0f) / w;
    // Shaders negate clip.y after VP multiply, so subtracting here shifts Vulkan screen Y by +jitterPxY.
    p[2][1] -= (jitterPxY * 2.0f) / h;
    return p;
}

glm::mat4 Camera::cameraRelativeViewProj(float aspect) const {
    return projectionMatrix(aspect) * viewRotationMatrix();
}

glm::mat4 Camera::cameraRelativeJitteredViewProj(
    float aspect, float jitterPxX, float jitterPxY, std::uint32_t width, std::uint32_t height) const {
    return jitteredProjectionMatrix(aspect, jitterPxX, jitterPxY, width, height) * viewRotationMatrix();
}

void Camera::halton23(std::uint32_t index, float& outX, float& outY) {
    auto radicalInverse = [](std::uint32_t idx, std::uint32_t base) -> float {
        float invBase = 1.0f / static_cast<float>(base);
        float invBi = invBase;
        float res = 0.0f;
        while (idx > 0u) {
            const std::uint32_t d = idx % base;
            res += static_cast<float>(d) * invBi;
            idx /= base;
            invBi *= invBase;
        }
        return res;
    };
    const std::uint32_t phase = (index % 16u) + 1u;
    outX = radicalInverse(phase, 2u) - 0.5f;
    outY = radicalInverse(phase, 3u) - 0.5f;
}

void Camera::orbit(float deltaYaw, float deltaPitch) {
    yawRadians -= deltaYaw;
    pitchRadians = std::clamp(pitchRadians + deltaPitch, -1.52f, 1.52f);
}

void Camera::pan(float deltaX, float deltaY) {
    const glm::vec3 pos = position();
    const glm::vec3 forward = glm::normalize(target - pos);
    const glm::vec3 right = glm::normalize(glm::cross(glm::vec3(0.0f, 1.0f, 0.0f), forward));
    const glm::vec3 up = glm::cross(forward, right);
    const float scale = distance * 0.0015f;
    target += (-right * deltaX + up * deltaY) * scale;
}

void Camera::zoom(float wheelSteps) {
    distance = std::clamp(distance * std::pow(0.88f, wheelSteps), 0.15f, 200.0f);
}

void Camera::focusBounds(const glm::vec3& boundsMin, const glm::vec3& boundsMax) {
    const glm::vec3 extent = boundsMax - boundsMin;
    const float radius = std::max(0.5f, glm::length(extent) * 0.5f);
    target = (boundsMin + boundsMax) * 0.5f;
    distance = std::clamp(radius * 2.4f, 0.8f, 60.0f);
}

void Camera::snapFront(bool opposite) {
    yawRadians = opposite ? 0.0f : 3.14159265f;
    pitchRadians = 0.05f;
}

void Camera::snapRight(bool opposite) {
    yawRadians = opposite ? -1.5707963f : 1.5707963f;
    pitchRadians = 0.05f;
}

void Camera::snapTop(bool opposite) {
    yawRadians = 0.0f;
    pitchRadians = opposite ? -1.50f : 1.50f;
}

} // namespace ev

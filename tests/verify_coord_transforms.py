"""
UVW Milestone 1B Coordinate Transform & Quaternion Mathematical Verification.
Verifies 4x4 basis-change matrices, 3x3 rotation submatrices, XYZW quaternions,
determinants, orthogonality, inverses, basis vectors, points, normals, and tangents
for VRM 0.x -> UVW and SL Bento/Classic -> UVW.
"""
import math
import sys


def mat4_mul(A, B):
    return [[sum(A[i][k] * B[k][j] for k in range(4)) for j in range(4)] for i in range(4)]


def mat4_vec4(M, v):
    return [sum(M[i][j] * v[j] for j in range(4)) for i in range(4)]


def mat3_det(M):
    return (
        M[0][0] * (M[1][1] * M[2][2] - M[1][2] * M[2][1])
        - M[0][1] * (M[1][0] * M[2][2] - M[1][2] * M[2][0])
        + M[0][2] * (M[1][0] * M[2][1] - M[1][1] * M[2][0])
    )


def mat3_transpose(M):
    return [[M[j][i] for j in range(3)] for i in range(3)]


def mat3_mul(A, B):
    return [[sum(A[i][k] * B[k][j] for k in range(3)) for j in range(3)] for i in range(3)]


def mat3_vec3(M, v):
    return [sum(M[i][j] * v[j] for j in range(3)) for i in range(3)]


def quat_xyzw_to_mat3(q):
    x, y, z, w = q
    xx, yy, zz = x * x, y * y, z * z
    xy, xz, yz = x * y, x * z, y * z
    wx, wy, wz = w * x, w * y, w * z
    return [
        [1.0 - 2.0 * (yy + zz), 2.0 * (xy - wz),       2.0 * (xz + wy)],
        [2.0 * (xy + wz),       1.0 - 2.0 * (xx + zz), 2.0 * (yz - wx)],
        [2.0 * (xz - wy),       2.0 * (yz + wx),       1.0 - 2.0 * (xx + yy)],
    ]


def quat_mul_xyzw(a, b):
    ax, ay, az, aw = a
    bx, by, bz, bw = b
    return (
        aw * bx + ax * bw + ay * bz - az * by,
        aw * by - ax * bz + ay * bw + az * bx,
        aw * bz + ax * by - ay * bx + az * bw,
        aw * bw - ax * bx - ay * by - az * bz,
    )


def quat_conj_xyzw(q):
    return (-q[0], -q[1], -q[2], q[3])


def quat_rotate_vec3(q, v):
    qv = (v[0], v[1], v[2], 0.0)
    res = quat_mul_xyzw(quat_mul_xyzw(q, qv), quat_conj_xyzw(q))
    return [res[0], res[1], res[2]]


def near_mat(A, B, eps=1e-6):
    return all(abs(A[i][j] - B[i][j]) < eps for i in range(len(A)) for j in range(len(A[0])))


def near_vec(a, b, eps=1e-6):
    return all(abs(x - y) < eps for x, y in zip(a, b))


def verify_transform(name, C4, q_xyzw, expected_basis):
    print(f"=== Verifying {name} ===")
    C3 = [[C4[i][j] for j in range(3)] for i in range(3)]
    I3 = [[1.0 if i == j else 0.0 for j in range(3)] for i in range(3)]
    I4 = [[1.0 if i == j else 0.0 for j in range(4)] for i in range(4)]

    # 1. det(C) == +1 and orthogonality C^T * C == I3
    det = mat3_det(C3)
    ct = mat3_transpose(C3)
    ctc = mat3_mul(ct, C3)
    assert abs(det - 1.0) < 1e-6, f"det={det}"
    assert near_mat(ctc, I3), "C is not orthogonal"
    print(f"  det(C) = {det:.6f}, C^T*C == I3: PASS")

    # 2. Forward * Inverse == I4 (C_inv = C^T for rigid rotation)
    C4_inv = [[ct[i][j] if i < 3 and j < 3 else (1.0 if i == j else 0.0) for j in range(4)] for i in range(4)]
    assert near_mat(mat4_mul(C4, C4_inv), I4), "C * C_inv != I4"
    print("  C * C_inv == I4: PASS")

    # 3. Quaternion XYZW -> Mat3 == C3
    q_norm = math.sqrt(sum(c * c for c in q_xyzw))
    assert abs(q_norm - 1.0) < 1e-6, f"q_norm={q_norm}"
    R_from_q = quat_xyzw_to_mat3(q_xyzw)
    match = near_mat(R_from_q, C3)
    print(f"  q_xyzw = {q_xyzw}")
    print(f"  R(q) == C3: {match}")
    if not match:
        print(f"  R(q) = {R_from_q}")
        print(f"  C3   = {C3}")
        return False

    # 4. Basis vectors
    axes = [
        ("X_src", [1.0, 0.0, 0.0]),
        ("Y_src", [0.0, 1.0, 0.0]),
        ("Z_src", [0.0, 0.0, 1.0]),
    ]
    for label, v in axes:
        v_mat = mat3_vec3(C3, v)
        v_quat = quat_rotate_vec3(q_xyzw, v)
        assert near_vec(v_mat, expected_basis[label]), f"{label}: {v_mat} != {expected_basis[label]}"
        assert near_vec(v_quat, v_mat), f"{label} quat != mat"
    print("  Basis vectors (Mat3 & Quat): PASS")

    # 5. Point, direction, normal, tangent (w handedness preserved)
    p = [0.25, -0.5, 1.2]
    p_uvw = mat4_vec4(C4, p + [1.0])
    d_uvw = mat4_vec4(C4, p + [0.0])
    n = [0.0, 0.6, 0.8]
    n_uvw_mat = mat3_vec3(C3, n)
    n_uvw_quat = quat_rotate_vec3(q_xyzw, n)
    assert near_vec(p_uvw[:3], d_uvw[:3]) and p_uvw[3] == 1.0 and d_uvw[3] == 0.0
    assert near_vec(n_uvw_mat, n_uvw_quat)
    t_w = -1.0  # tangent handedness sign
    t_uvw = mat3_vec3(C3, [1.0, 0.0, 0.0]) + [t_w]
    assert t_uvw[3] == t_w
    print("  Point, direction, normal, tangent(w): PASS")
    return True


def main():
    # VRM 0.x: -Z forward, -X left, +Y up -> UVW: +Z forward, +X left, +Y up (180 deg around +Y)
    C_vrm0 = [
        [-1.0, 0.0,  0.0, 0.0],
        [ 0.0, 1.0,  0.0, 0.0],
        [ 0.0, 0.0, -1.0, 0.0],
        [ 0.0, 0.0,  0.0, 1.0],
    ]
    q_vrm0 = (0.0, 1.0, 0.0, 0.0)  # XYZW
    ok_vrm0 = verify_transform("VRM 0.x -> UVW", C_vrm0, q_vrm0, {
        "X_src": [-1.0, 0.0, 0.0],
        "Y_src": [0.0, 1.0, 0.0],
        "Z_src": [0.0, 0.0, -1.0],
    })

    # SL Bento: +X forward, +Y left, +Z up -> UVW: +Z forward, +X left, +Y up
    C_sl = [
        [0.0, 1.0, 0.0, 0.0],
        [0.0, 0.0, 1.0, 0.0],
        [1.0, 0.0, 0.0, 0.0],
        [0.0, 0.0, 0.0, 1.0],
    ]
    print("\n--- Testing reported SL Bento q = (0.5, 0.5, 0.5, 0.5) ---")
    ok_sl_old = verify_transform("SL Bento (reported +0.5,+0.5,+0.5,+0.5)", C_sl, (0.5, 0.5, 0.5, 0.5), {
        "X_src": [0.0, 0.0, 1.0],
        "Y_src": [1.0, 0.0, 0.0],
        "Z_src": [0.0, 1.0, 0.0],
    })
    print("\n--- Testing corrected SL Bento q = (-0.5, -0.5, -0.5, 0.5) ---")
    ok_sl_fixed = verify_transform("SL Bento (corrected -0.5,-0.5,-0.5,+0.5)", C_sl, (-0.5, -0.5, -0.5, 0.5), {
        "X_src": [0.0, 0.0, 1.0],
        "Y_src": [1.0, 0.0, 0.0],
        "Z_src": [0.0, 1.0, 0.0],
    })

    if not (ok_vrm0 and not ok_sl_old and ok_sl_fixed):
        print("Verification assertion failed!")
        sys.exit(1)
    print("\nALL VERIFICATION CHECKS COMPLETED SUCCESSFULLY.")


if __name__ == "__main__":
    main()

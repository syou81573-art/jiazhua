#ifndef GW_MOTOR_PRODUCT_PROFILE_H
#define GW_MOTOR_PRODUCT_PROFILE_H
/* Editable soft-limit defaults only; no fixed mechanical angle restriction.
 * Positive motion opens. Native product reference is calibrated separately. */
#define GW_MOTOR_DEFAULT_SOFT_MIN_RAD (-1.745329252f)
#define GW_MOTOR_DEFAULT_SOFT_MAX_RAD ( 2.443460953f)
#define GW_MOTOR_OPEN_SIGN 1.0f
#ifndef GW_MOTOR_PRODUCT_NATIVE_ZERO
#define GW_MOTOR_PRODUCT_NATIVE_ZERO 0.0f
#endif
#define GW_MOTOR_MAX_CONTROL_MHZ 200000u
#define GW_MOTOR_MAX_FEEDBACK_MHZ 200000u
#define GW_MOTOR_STATUS_STALE_US 20000u
#define GW_MOTOR_STOP_SPEED_RAD_S 0.02f
#define GW_MOTOR_STOP_TIMEOUT_US 500000u
/* HEMM XQ2 codec limits; read back current 0x0003/0x0104/0x0105 at boot. */
#define GW_MOTOR_BACKEND_VELOCITY_MAX 9.0f
#define GW_MOTOR_BACKEND_ACCELERATION_MAX 100.0f
#define GW_MOTOR_BACKEND_TORQUE_MAX 3.0f
#define GW_MOTOR_BACKEND_KP_MAX 50.0f
#define GW_MOTOR_BACKEND_KD_MAX 5.0f
#endif

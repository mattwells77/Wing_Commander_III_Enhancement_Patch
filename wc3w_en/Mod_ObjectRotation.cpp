/*
The MIT License (MIT)
Copyright © 2025 Matt Wells

Permission is hereby granted, free of charge, to any person obtaining a copy of this
software and associated documentation files (the “Software”), to deal in the
Software without restriction, including without limitation the rights to use, copy,
modify, merge, publish, distribute, sublicense, and/or sell copies of the Software,
and to permit persons to whom the Software is furnished to do so, subject to the
following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED “AS IS”, WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED,
INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A
PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT
HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF
CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE
OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
*/

#include "pch.h"
#include "modifications.h"
#include "memwrite.h"
#include "configTools.h"
#include "wc3w.h"


DWORD space_frame_time_24_fps = 0;


//_________________________________________________
static float Rotation_to_Radians(LONG rotation_val) {
    //trim exccesive rotations to within -46080 and 46080, 180 deg in either direction.
    LONG temp = rotation_val;
    if (rotation_val < -46080) {
        temp = (46079 - rotation_val) / 92160;
        temp *= 92160;
        rotation_val += temp;
    }
    if (rotation_val > 46080) {
        temp = (46079 + rotation_val) / 92160;
        temp *= 92160;
        temp *= -1;
        rotation_val += temp;
    }
    //convert rotation integer value to radians
    //rotation_val / (46080/PI)
    return  (float)rotation_val / 14667.719555349074144460327632411f;
}


//_________________________________________________________
static void CopyMatrix3x3(float to[3][3], float from[3][3]) {
    for (int i = 0; i < 3; i++) {
        for (int k = 0; k < 3; k++)
            to[i][k] = from[i][k];
    }
}

static void CopyMatrix3x3(LONG to[3][3], LONG from[3][3]) {
    for (int i = 0; i < 3; i++) {
        for (int k = 0; k < 3; k++)
            to[i][k] = from[i][k];
    }
}

static void CopyMatrix3x3(LONG to[3][3], float from[3][3]) {
    for (int i = 0; i < 3; i++) {
        for (int k = 0; k < 3; k++)
            to[i][k] = (LONG)round(from[i][k] * 256);
    }
}

static void CopyMatrix3x3(float to[3][3], LONG from[3][3]) {
    for (int i = 0; i < 3; i++) {
        for (int k = 0; k < 3; k++)
            to[i][k] = (float)from[i][k] / 256.0f;
    }
}


//________________________________________________________________________________________
static void MultiplyMatrices3x3(float first[3][3], float second[3][3], float result[3][3]) {

    for (int i = 0; i < 3; ++i) {
        for (int j = 0; j < 3; ++j) {
            for (int k = 0; k < 3; ++k) {
                result[i][j] += first[i][k] * second[k][j];
            }
        }
    }
}


//________________________________________
static float Vector3_GetNormal(float a[3]) {

    float normal = 0.0f;

    for (int i = 0; i < 3; i++)
        normal += a[i] * a[i];

    return sqrt(normal);
}


//_____________________________________________________
static float Vector3_DotProduct(float a[3], float b[3]) {

    float vecProduct = 0.0f;

    for (int i = 0; i < 3; i++)
        vecProduct += a[i] * b[i];

    return  vecProduct;
}


//_______________________________________________________________________
static void Vector3_CrossProduct(float a[3], float b[3], float result[3]) {
    result[0] = a[1] * b[2] - a[2] * b[1];
    result[1] = a[2] * b[0] - a[0] * b[2];
    result[2] = a[0] * b[1] - a[1] * b[0];
}


//___________________________________________________________________
static void Vector3_Subtract(float a[3], float b[3], float result[3]) {

    for (int i = 0; i < 3; i++)
        result[i] = a[i] - b[i];
}


//_______________________________________________________________
static void Vector3_Multi(float a[3], float val, float result[3]) {

    for (int i = 0; i < 3; i++)
        result[i] = a[i] * val;
}

/*
//_______________________________________
static void Vector3_Normalize(float a[3]) {

    float norm = Vector3_GetNormal(a);
    a[0] /= norm;
    a[1] /= norm;
    a[2] /= norm;
}


//_________________________________________________________
static float Vector3_DotProductNorm(float a[3], float b[3]) {

    float norm = Vector3_GetNormal(b);
    float vecProduct = 0.0f;

    for (int i = 0; i < 3; i++)
        vecProduct += a[i] * b[i];

    return  vecProduct / (norm * norm);
}


//_________________________________________________________________
static void OrthonormalizeMatrix3x3_GramSchmidt(float matrix[3][3]) {

    float v[3][3]{ 0.0f };
    for (int k = 0; k < 3; k++) {
        for (int i = 0; i < 3; i++) {
            if (k == 0)
                v[k][i] = matrix[k][i];
            else if (k == 1)
                v[k][i] = matrix[k][i] - Vector3_DotProductNorm(matrix[k], v[0]) * v[0][i];
            else if (k == 2)
                v[k][i] = matrix[k][i] - Vector3_DotProductNorm(matrix[k], v[0]) * v[0][i] - Vector3_DotProductNorm(matrix[k], v[1]) * v[1][i];
        }
        for (int i = 0; i < 3; i++)
            matrix[k][i] = v[k][i] * (1.0f / Vector3_GetNormal(v[k]));// Normalise 3 vectors and store to Results
    }
    return;
}
*/

//__________________________________________________________________________
//This method was taken from "Direction Cosine Matrix IMU: Theory" by William Premerlani and Paul Bizard.
static void OrthonormalizeMatrix3x3_PremerlaniBizard(float rot_matrix[3][3]) {

    float x_ori[3]{ rot_matrix[0][0], rot_matrix[1][0], rot_matrix[2][0] };
    float y_ori[3]{ rot_matrix[0][1], rot_matrix[1][1], rot_matrix[2][1] };
    float z_ori[3]{ rot_matrix[0][2], rot_matrix[1][2], rot_matrix[2][2] };

    float x_mod[3]{ rot_matrix[0][0], rot_matrix[1][0], rot_matrix[2][0] };
    float y_mod[3]{ rot_matrix[0][1], rot_matrix[1][1], rot_matrix[2][1] };
    float z_mod[3]{ rot_matrix[0][2], rot_matrix[1][2], rot_matrix[2][2] };

    //x_vec_new = x_vec - (error_xy / 2) * y_vec;
    //y_vec_new = y_vec - (error_xy / 2) * x_vec;
    //adjust to z also, for greater accuracy.

    //get the error between axes xyz.
    float error_xy = 0.5f * Vector3_DotProduct(x_ori, y_ori);
    float error_zy = 0.5f * Vector3_DotProduct(z_ori, y_ori);
    float error_zx = 0.5f * Vector3_DotProduct(z_ori, x_ori);

    float error_v[3]{};

    //adjust x to half the xy error.
    Vector3_Multi(y_ori, error_xy, error_v);
    Vector3_Subtract(x_mod, error_v, x_mod);
    //adjust x to half the zx error.
    Vector3_Multi(z_ori, error_zx, error_v);
    Vector3_Subtract(x_mod, error_v, x_mod);


    //adjust y to half the xy error.
    Vector3_Multi(x_ori, error_xy, error_v);
    Vector3_Subtract(y_mod, error_v, y_mod);
    //adjust y to half the zy error.
    Vector3_Multi(z_ori, error_zy, error_v);
    Vector3_Subtract(y_mod, error_v, y_mod);

    //adjust z to half the zy error.
    //Vector3_Multi(y_ori, error_zy, error_v);
    //Vector3_Subtract(z_mod, error_v, z_mod);
    //adjust z to half the zx error.
    //Vector3_Multi(x_ori, error_zx, error_v);
    //Vector3_Subtract(z_mod, error_v, z_mod);
    Vector3_CrossProduct(x_mod, y_mod, z_mod);


    //scale the rows of the matrix to assure that each has a magnitude equal to one using Taylor’s expansion.
    //x_vec_norm = 0.5 * (3 - dotproduct(x_vec, x_vec)) * x_vec;

    Vector3_Multi(x_mod, (3 - Vector3_DotProduct(x_mod, x_mod)), x_mod);
    Vector3_Multi(x_mod, 0.5, x_mod);

    Vector3_Multi(y_mod, (3 - Vector3_DotProduct(y_mod, y_mod)), y_mod);
    Vector3_Multi(y_mod, 0.5, y_mod);

    Vector3_Multi(z_mod, (3 - Vector3_DotProduct(z_mod, z_mod)), z_mod);
    Vector3_Multi(z_mod, 0.5, z_mod);


    rot_matrix[0][0] = x_mod[0];
    rot_matrix[1][0] = x_mod[1];
    rot_matrix[2][0] = x_mod[2];

    rot_matrix[0][1] = y_mod[0];
    rot_matrix[1][1] = y_mod[1];
    rot_matrix[2][1] = y_mod[2];

    rot_matrix[0][2] = z_mod[0];
    rot_matrix[1][2] = z_mod[1];
    rot_matrix[2][2] = z_mod[2];
}


//___________________________________________________________________________
static void Update_Object_Rotation(LONG i_obj_matrix[3][3], LONG* obj_struct) {

    //maintain a float version of the player rotation matrix for greater accuracy.
    static int player_matrix_enabled = ConfigReadInt(L"SPACE", L"ENABLE_ENHANCED_PLAYER_ROTATION_MATRIX", CONFIG_SPACE_ENABLE_ENHANCED_PLAYER_ROTATION_MATRIX);
    static LONG i_player_matrix_prev[3][3]{ 0 };
    static float f_player_matrix[3][3]{ 0.0f };

    LONG p_axis = obj_struct[19];
    LONG y_axis = obj_struct[20];
    LONG r_axis = obj_struct[21];

    bool is_player = false;
    if (player_matrix_enabled && (void*)(obj_struct[2]) == *pp_wc3_player_obj_struct)
        is_player = true;

    float f_y_axis = Rotation_to_Radians(-y_axis);
    float f_p_axis = Rotation_to_Radians(-p_axis);
    float f_r_axis = Rotation_to_Radians(-r_axis);

    float f_calc_matrix[3][3]{ 0.0f };
    float f_ret_matrix[3][3]{ 0.0f };

    float sinP = sin(f_p_axis);
    float cosP = cos(f_p_axis);
    float sinR = sin(f_r_axis);
    float cosR = cos(f_r_axis);
    float sinY = sin(f_y_axis);
    float cosY = cos(f_y_axis);

    f_calc_matrix[0][0] = cosR * cosY;
    f_calc_matrix[0][1] = sinP * sinR * cosY - cosP * sinY;
    f_calc_matrix[0][2] = sinP * sinY + cosP * sinR * cosY;
    f_calc_matrix[1][0] = cosR * sinY;
    f_calc_matrix[1][1] = cosP * cosY + sinP * sinR * sinY;
    f_calc_matrix[1][2] = cosP * sinR * sinY - sinP * cosY;
    f_calc_matrix[2][0] = -sinR;
    f_calc_matrix[2][1] = sinP * cosR;
    f_calc_matrix[2][2] = cosP * cosR;

    if (is_player) {
        //check if matrix was altered outside this function, when auto piloting etc.
        bool matrix_changed = false;
        for (int i = 0; i < 3; i++) {
            for (int k = 0; k < 3; k++)
                if (i_obj_matrix[i][k] != i_player_matrix_prev[i][k])
                    matrix_changed = true;
        }
        //update (float)player matrix if main (integer)matrix was altered outside of this function. 
        if (matrix_changed) {
            //Debug_Info("Player Matrix Changed");
            CopyMatrix3x3(f_player_matrix, i_obj_matrix);
        }
        //add new rotations to return matrix (player).
        MultiplyMatrices3x3(f_calc_matrix, f_player_matrix, f_ret_matrix);

        CopyMatrix3x3(f_player_matrix, f_ret_matrix);
    }
    else {
        float f_obj_matrix[3][3]{ 0.0f };

        CopyMatrix3x3(f_obj_matrix, i_obj_matrix);
        //add new rotation to return matrix (general object).
        MultiplyMatrices3x3(f_calc_matrix, f_obj_matrix, f_ret_matrix);
    }

    //fix accumulating errors when adding new rotations to low res (integer)matrix.
    OrthonormalizeMatrix3x3_PremerlaniBizard(f_ret_matrix);
    //OrthonormalizeMatrix3x3_GramSchmidt(ret_matrix);

    //update object matrix
    CopyMatrix3x3(i_obj_matrix, f_ret_matrix);

    //store the current player (integer)matrix for testing if altered outside this function.
    if (is_player)
        CopyMatrix3x3(i_player_matrix_prev, i_obj_matrix);
}


//________________________________________________________
static void __declspec(naked) update_object_rotation(void) {

    __asm {
        pushad
        mov ecx, dword ptr ds : [edi + 0x8]
        add ecx, 0x34
        push edi
        push ecx
        call Update_Object_Rotation
        add esp, 0x8
        popad

        ret
    }
}


//__________________________________________________________________________________________________________
static void Update_General_Rotation(LONG i_obj_matrix[3][3], LONG* p_p_axis, LONG* p_r_axis, LONG* p_y_axis) {

    //Debug_Info("Update_General_Rotation p%d, y%d, r%d", -*p_p_axis, *p_y_axis, *p_r_axis);

    float f_y_axis = Rotation_to_Radians(-*p_y_axis);
    float f_p_axis = Rotation_to_Radians(-*p_p_axis);
    float f_r_axis = Rotation_to_Radians(-*p_r_axis);

    float f_calc_matrix[3][3]{ 0.0f };
    float f_ret_matrix[3][3]{ 0.0f };

    float sinP = sin(f_p_axis);
    float cosP = cos(f_p_axis);
    float sinR = sin(f_r_axis);
    float cosR = cos(f_r_axis);
    float sinY = sin(f_y_axis);
    float cosY = cos(f_y_axis);

    f_calc_matrix[0][0] = cosR * cosY;
    f_calc_matrix[0][1] = sinP * sinR * cosY - cosP * sinY;
    f_calc_matrix[0][2] = sinP * sinY + cosP * sinR * cosY;
    f_calc_matrix[1][0] = cosR * sinY;
    f_calc_matrix[1][1] = cosP * cosY + sinP * sinR * sinY;
    f_calc_matrix[1][2] = cosP * sinR * sinY - sinP * cosY;
    f_calc_matrix[2][0] = -sinR;
    f_calc_matrix[2][1] = sinP * cosR;
    f_calc_matrix[2][2] = cosP * cosR;

    float f_obj_matrix[3][3]{ 0.0f };

    CopyMatrix3x3(f_obj_matrix, i_obj_matrix);
    //add new rotation to return matrix (general object).
    MultiplyMatrices3x3(f_calc_matrix, f_obj_matrix, f_ret_matrix);

    //fix accumulating errors when adding new rotations to low res (integer)matrix.
    OrthonormalizeMatrix3x3_PremerlaniBizard(f_ret_matrix);
    //OrthonormalizeMatrix3x3_GramSchmidt(ret_matrix);

    //update object matrix
    CopyMatrix3x3(i_obj_matrix, f_ret_matrix);
}


//__________________________________________________________
static void __declspec(naked) update_general_rotation(void) {

    __asm {
        push ebp
        push esi
        push edi

        push[esp + 0x18]
        push[esp + 0x18]
        push[esp + 0x18]
        push ecx
        call Update_General_Rotation
        add esp, 0x10

        pop edi
        pop esi
        pop ebp

        ret 0x0C
    }
}


//___________________________________________________________________________________________________________
static void Update_Asteroid_Rotation(LONG i_obj_matrix[3][3], LONG* p_p_axis, LONG* p_r_axis, LONG* p_y_axis) {

    LONG p_axis = *p_p_axis;
    LONG y_axis = *p_y_axis;
    LONG r_axis = *p_r_axis;

    //Set min rotation threshold to maintain motion.
    //This will make asteroids spin faster at higher FPS but will look smoother. 
    if (p_axis > 0 && p_axis < 35)
        p_axis = 35;
    else if (p_axis < 0 && p_axis > -35)
        p_axis = -35;
    if (y_axis > 0 && y_axis < 35)
        y_axis = 35;
    else if (y_axis < 0 && y_axis > -35)
        y_axis = -35;
    if (r_axis > 0 && r_axis < 35)
        r_axis = 35;
    else if (r_axis < 0 && r_axis > -35)
        r_axis = -35;

    Update_General_Rotation(i_obj_matrix, &p_axis, &r_axis, &y_axis);
}


//__________________________________________________________
static void __declspec(naked) update_asteroid_rotation(void) {

    __asm {
        push ebp
        push esi
        push edi

        push[esp + 0x18]
        push[esp + 0x18]
        push[esp + 0x18]
        push ecx
        call Update_Asteroid_Rotation
        add esp, 0x10

        pop edi
        pop esi
        pop ebp

        ret 0x0C
    }
}


//_____________________________________________________________________________
static void Update_Cap_Ship_Rotation(LONG i_obj_matrix[3][3], LONG* obj_struct) {

    Update_General_Rotation(i_obj_matrix, &obj_struct[17], &obj_struct[19], &obj_struct[18]);
}


//__________________________________________________________
static void __declspec(naked) update_cap_ship_rotation(void) {

    __asm {
        pushad
        mov ecx, dword ptr ds : [esi + 0x8]
        add ecx, 0x34
        push esi
        push ecx
        call Update_Cap_Ship_Rotation
        add esp, 0x8
        popad

        ret
    }
}


//____________________________________________________________________________________________________________________
static void Update_Object_Turret_Rotation(LONG i_obj_matrix[3][3], LONG* p_yaw_axis_offset, LONG* p_pitch_axis_offset) {

    float f_y_axis = Rotation_to_Radians(-*p_yaw_axis_offset);
    float f_p_axis = Rotation_to_Radians(*p_pitch_axis_offset);

    float f_calc_matrix[3][3]{ 0.0f };
    float f_ret_matrix[3][3]{ 0.0f };
    float f_obj_matrix[3][3]{ 0.0f };

    float sinP = sin(f_p_axis);
    float cosP = cos(f_p_axis);
    float sinY = sin(f_y_axis);
    float cosY = cos(f_y_axis);

    f_calc_matrix[0][0] = cosY;
    f_calc_matrix[0][1] = -cosP * sinY;
    f_calc_matrix[0][2] = sinP * sinY;
    f_calc_matrix[1][0] = sinY;
    f_calc_matrix[1][1] = cosP * cosY;
    f_calc_matrix[1][2] = -sinP * cosY;
    f_calc_matrix[2][0] = 0;
    f_calc_matrix[2][1] = sinP;
    f_calc_matrix[2][2] = cosP;

    CopyMatrix3x3(f_obj_matrix, i_obj_matrix);
    //add new rotation to return matrix (general object).
    MultiplyMatrices3x3(f_calc_matrix, f_obj_matrix, f_ret_matrix);

    //fix accumulating errors when adding new rotations to low res (integer)matrix.
    OrthonormalizeMatrix3x3_PremerlaniBizard(f_ret_matrix);
    //OrthonormalizeMatrix3x3_GramSchmidt(ret_matrix);

    //update object matrix
    CopyMatrix3x3(i_obj_matrix, f_ret_matrix);
}


//_______________________________________________________________
static void __declspec(naked) update_object_turret_rotation(void) {

    __asm {
        pushad
        lea eax, [esi + 0xB0]
        push ebx
        push eax
        push edi
        call Update_Object_Turret_Rotation
        add esp, 0xC
        popad

        ret
    }
}


//__________________________________________________________________________________
static void Update_Missile_Pitch(LONG i_obj_matrix[3][3], LONG* p_pitch_axis_offset) {

    float f_p_axis = Rotation_to_Radians(-*p_pitch_axis_offset);

    float f_calc_matrix[3][3]{ 0.0f };
    float f_ret_matrix[3][3]{ 0.0f };
    float f_obj_matrix[3][3]{ 0.0f };

    float sinP = sin(f_p_axis);
    float cosP = cos(f_p_axis);

    f_calc_matrix[0][0] = 1.0f;
    f_calc_matrix[0][1] = 0;
    f_calc_matrix[0][2] = 0;
    f_calc_matrix[1][0] = 0;
    f_calc_matrix[1][1] = cosP;
    f_calc_matrix[1][2] = -sinP;
    f_calc_matrix[2][0] = 0;
    f_calc_matrix[2][1] = sinP;
    f_calc_matrix[2][2] = cosP;
   
    CopyMatrix3x3(f_obj_matrix, i_obj_matrix);
    //add new rotation to return matrix (general object).
    MultiplyMatrices3x3(f_calc_matrix, f_obj_matrix, f_ret_matrix);

    //fix accumulating errors when adding new rotations to low res (integer)matrix.
    OrthonormalizeMatrix3x3_PremerlaniBizard(f_ret_matrix);
    //OrthonormalizeMatrix3x3_GramSchmidt(ret_matrix);

    //update object matrix
    CopyMatrix3x3(i_obj_matrix, f_ret_matrix);
}


//______________________________________________________
static void __declspec(naked) update_missile_pitch(void) {

    __asm {

        push ebp
        push esi

        push eax
        push ecx
        call Update_Missile_Pitch
        add esp, 0x8
        
        pop esi
        pop ebp
        ret
    }
}


//__________________________________________________________________
static void __declspec(naked) fix_keyboard_pitch_yaw_precision(void) {

    __asm {
        mov eax, dword ptr ds:[esi+0x650]
        shl edx, 0x4
        shl ecx, 0x4
        ret
    }
}


//____________________________________________________________________
static void PC_Rotation_Calulations(void* obj_struct, LONG frame_time) {

    void* ship_properties = ((void**)obj_struct)[1];

    LONG ship_pitch_modifier = ((LONG*)ship_properties)[1];
    LONG ship_yaw_modifier = ((LONG*)ship_properties)[2];
    LONG ship_roll_modifier = ((LONG*)ship_properties)[3];

    LONG raw_pitch = ((LONG*)obj_struct)[26];
    LONG raw_yaw = ((LONG*)obj_struct)[27];
    LONG raw_roll = ((LONG*)obj_struct)[28];

    //frame_time represented in units of 256th's of a second.
    //frame_time = 65536 / (frame_rate * 256);
    float f_frame_time = frame_time / 256.0f;

    //preform rotation calulations for next rendering.
    float f_pitch = (float)raw_pitch * ship_pitch_modifier * f_frame_time;
    float f_yaw = (float)raw_yaw * ship_yaw_modifier * f_frame_time;
    float f_roll = (float)raw_roll * ship_roll_modifier * f_frame_time;

    //set new rotation offsets for matrix update.
    ((LONG*)obj_struct)[19] = (LONG)f_pitch; //obj_struct.pitch_axis
    ((LONG*)obj_struct)[20] = (LONG)f_yaw; //obj_struct.yaw_axis
    ((LONG*)obj_struct)[21] = (LONG)f_roll; //obj_struct.roll_axis
}


//_________________________________________________________
static void __declspec(naked) pc_rotation_calulations(void) {

    __asm {
        
        mov ecx, dword ptr ss:[esp+0x2C]
        push edi

        push ecx
        push edi
        call PC_Rotation_Calulations
        add esp, 0x8

        pop edi

        mov ebp, dword ptr ds : [edi + 0x68]//pitch
        mov esi, dword ptr ds : [edi + 0x6C]//yaw
        ret
    }
}


//______________________________________________________________
static void __declspec(naked) regulate_destroyed_ship_spin(void) {
    //original value 2560 = 10(frame time x 4 for 24fps) x 256 which should be space_frame_time_ms_x4 * 256;
    __asm {
        mov eax, p_wc3_space_frame_time
        mov eax, dword ptr ds : [eax]
        shl eax, 8
        ret
    }
}


//_____________________________________________________________
static void Update_Movement_Time_24_FPS(DWORD space_frame_time) {
    //allows slow rotating ships to move at high FPS by limiting movement to 24 Hz and accumulating the time multiplier during the frames in between.
    static DWORD accumulated_ft = space_frame_time;
    static bool move_now = false;

    if (space_frame_time < 10) {
        if (!move_now) {
            if (accumulated_ft >= 10) {
                move_now = true;
                space_frame_time_24_fps = accumulated_ft;
                //Debug_Info("space_frame_time_24_fps: %d", space_frame_time_24_fps);
            }
            else
                accumulated_ft += space_frame_time;

        }
        else if (move_now) {
            accumulated_ft = space_frame_time;
            move_now = false;
            space_frame_time_24_fps = 0;
        }
    }
    else {
        space_frame_time_24_fps = space_frame_time;
        accumulated_ft = space_frame_time;
        move_now = false;
    }
    //original code, set p_wc4_space_frame_time.
    *p_wc3_space_frame_time = space_frame_time;
}


//_____________________________________________________________
static void __declspec(naked) update_movement_time_24_fps(void) {

    __asm {
        push edx
        push ebp
        push edi


        push eax
        call Update_Movement_Time_24_FPS
        add esp, 0x4

        pop edi
        pop ebp
        pop edx
        ret
    }
}


//______________________________________________________________
static LONG MULTI_ARG1_BY_TIMING24_DIV_256(LONG arg1, LONG arg2) {
    LONGLONG val = (LONGLONG)arg1 * space_frame_time_24_fps;
    return LONG(val >> 8);
}


//_________________________________
void Modifications_ObjectRotation() {

    //-----Player-Object-rotation-improvements-------------------------------
    //fix minor drifting due to integer rounding when performing pc rotation calculations.
    MemWrite16(0x427425, 0x478B, 0xE890);
    FuncWrite32(0x427427, 0x08E0C168, (DWORD)&pc_rotation_calulations);
    //jump over original rotation calculations.
    MemWrite8(0x42742B, 0x8B, 0xE9);//JMP 004275BC
    MemWrite32(0x42742C, 0x4C4789E8, 0x018C);

    //update object rotation matrix.
    MemWrite16(0x427AE4, 0x478D, 0xE890);
    FuncWrite32(0x427AE6, 0x084F8B50, (DWORD)&update_object_rotation);
    //jump over regular rotation update functions
    MemWrite16(0x427AEA, 0x8350, 0x22EB);//JMP SHORT 00427B0E
    MemWrite16(0x427AEC, 0x34C1, 0x9090);
    //-----------------------------------------------------------------------
    
    /*no longer needed, replaced by "pc_rotation_calulations" function.
    //-------------Increase the precision of axis motion for the player object from 32(-16 to 16) to 512(-256 to 256)---------------
    //---in function at 0x427310, updating object matrix----------
    //null player pitch modifiers so that higher precision values are scaled correctly.
    MemWrite16(0x427428, 0xE0C1, 0x9090);
    MemWrite8(0x42742A, 0x08, 0x90);
    MemWrite16(0x427430, 0xFDC1, 0x9090);
    MemWrite8(0x427432, 0x04, 0x90);

    //null player yaw modifiers so that higher precision values are scaled correctly.
    MemWrite16(0x427460, 0xE0C1, 0x9090);
    MemWrite8(0x427462, 0x08, 0x90);
    MemWrite16(0x427468, 0xFEC1, 0x9090);
    MemWrite8(0x42746A, 0x04, 0x90);

    //null player roll modifiers so that higher precision values are scaled correctly.
    MemWrite16(0x427498, 0xE0C1, 0x9090);
    MemWrite8(0x42749A, 0x08, 0x90);
    MemWrite16(0x4274A0, 0xF9C1, 0x9090);
    MemWrite8(0x4274A2, 0x04, 0x90);
    //------------------------------------------------------------*/
    
    //----fix cockpit joystick hand position-----------
    //yaw divisor used for calculating image frame number.
    MemWrite32(0x42236D, 0xFFFFFFFA, -96);
    //pitch divisor used for calculating image frame number.
    MemWrite32(0x422372, 0x05, 80);
    //-------------------------------------------------
    
    //---in function at 0x429470, updating player motion vars--------
    //set keyboard roll 
    MemWrite32(0x429C08, 0xFFFFFFF0, -256);
    MemWrite32(0x429C30, 0x00000010, 256);

    //use high precision global value in place of low version when setting player yaw.
    MemWrite32(0x429C49, 0x4B24D0, 0x4B2324);
    //use high precision global value in place of low version when setting player pitch.
    MemWrite32(0x429C4E, 0x4B2330, 0x4B22CC);

    MemWrite16(0x42A2BA, 0x868B, 0xE890);
    FuncWrite32(0x42A2BC, 0x0650, (DWORD)&fix_keyboard_pitch_yaw_precision);

    //set keyboard roll 2nd ?
    MemWrite32(0x42A30D, 0xFFFFFFF0, -256);
    MemWrite32(0x42A33E, 0x00000010, 256);
    //---------------------------------------------------------------
    //------------------------------------------------------------------------------------------------------------------------------
    
    //-----Player-Object-turret-rotation-improvements-------------------------------
    //null player yaw modifiers so that higher precision values are scaled correctly.
    MemWrite16(0x449B6B, 0xE0C1, 0x9090);
    MemWrite8(0x449B6D, 0x08, 0x90);
    MemWrite16(0x449B6E, 0xF8C1, 0x9090);
    MemWrite8(0x449B70, 0x04, 0x90);
    //null player pitch modifiers so that higher precision values are scaled correctly.
    MemWrite16(0x449B94, 0xE0C1, 0x9090);
    MemWrite8(0x449B96, 0x08, 0x90);
    MemWrite16(0x449B97, 0xF8C1, 0x9090);
    MemWrite8(0x449B99, 0x04, 0x90);

    MemWrite16(0x449C12, 0x868D, 0xE890);
    FuncWrite32(0x449C14, 0xB0, (DWORD)&update_object_turret_rotation);
    //jump over regular turret rotation update functions
    MemWrite16(0x449C18, 0xCF8B, 0x0EEB);//JMP SHORT 00449C28
    //------------------------------------------------------------------------------

    //update missile rotation matrix, pitch
    MemWrite8(0x43AB4D, 0x50, 0x90);
    FuncReplace32(0x43AB4F, 0x03365D, (DWORD)&update_missile_pitch);
    MemWrite8(0x43AB53, 0xB9, 0x90);
    MemWrite32(0x43AB54, 0x4B0998, 0x90909090);
    MemWrite8(0x43AB58, 0xE8, 0x90);
    MemWrite32(0x43AB59, 0x033C23, 0x90909090);

    //bind destroyed ship spin to space frame time to regulate spin speed at different FPS.
    MemWrite8(0x46B204, 0xB8, 0xE8);
    FuncWrite32(0x46B205, 0x0A00, (DWORD)&regulate_destroyed_ship_spin);

    //-----Cap-Ship-rotation-improvements-------------------------------
    //update cap ship rotation matrix.
    MemWrite8(0x459D98, 0x8D, 0xE8);
    FuncWrite32(0x459D99, 0x4E8B4846, (DWORD)&update_cap_ship_rotation);
    //jump over regular rotation update functions
    MemWrite16(0x459D9D, 0x5008, 0x26EB);//JMP SHORT 00459DC5
    //------------------------------------------------------------------

    //----limits rotation/motion to 24 Hz. High frame rates were preventing cap ships movement due to rounding issues.------
    //set 24 Hz timer to regulate ship movement.
    MemWrite8(0x41F7ED, 0xA3, 0xE8);
    FuncWrite32(0x41F7EE, 0x4AB280, (DWORD)&update_movement_time_24_fps);

    //cap ships rotation time.
    FuncReplace32(0x459A3B, 0x015090, (DWORD)&MULTI_ARG1_BY_TIMING24_DIV_256);
    FuncReplace32(0x459A98, 0x015033, (DWORD)&MULTI_ARG1_BY_TIMING24_DIV_256);
    FuncReplace32(0x459AFC, 0x014FCF, (DWORD)&MULTI_ARG1_BY_TIMING24_DIV_256);
    
    //----------------------------------------------------------------------------------------------------------------------


    MemWrite8(0x46E750, 0x8B, 0xE9);
    FuncWrite32(0x46E751, 0x56042444, (DWORD)&update_general_rotation);

    FuncReplace32(0x4572ED, 0x01745F, (DWORD)&update_asteroid_rotation);
}
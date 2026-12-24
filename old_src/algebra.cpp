#include <math.h>
#include <Arduino.h> 

class Vec {
public:
    float x, y, z; 

    Vec(float x_, float y_, float z_) {
        x = x_; 
        y = y_; 
        z = z_; 
    }

    Vec() {
        x = 0; 
        y = 0; 
        z = 0; 
    }


    Vec operator+(Vec v) {
        return Vec(x + v.x, y + v.y, z + v.z); 
    }

    Vec operator-(Vec v) {
        return Vec(x - v.x, y - v.y, z - v.z); 
    }

    Vec operator*(float s) {
        return Vec(x * s, y * s, z * s); 
    }

    float mag() {
        return sqrt(x*x + y*y + z*z);
    }

    Vec norm() {
        float m = mag();
        return Vec(x/m, y/m, z/m);
    }

    Vec cross(Vec v) {
        return Vec(
            y * v.z - z * v.y,
            z * v.x - x * v.z,
            x * v.y - y * v.x
        );
    }

    void print() {
        Serial.print("("); Serial.print(x); Serial.print(", "); Serial.print(y); Serial.println(")"); 
    }
}; 

class Mat {
  public: 
  float vals[9]; 

  Mat(float vals_[]) {
    for (int i = 0; i < 9; ++i) vals[i] = vals_[i]; 
  }

  Vec operator*(Vec v)  {
    return Vec(
        vals[0]*v.x + vals[1]*v.y + vals[2]*v.z,
        vals[3]*v.x + vals[4]*v.y + vals[5]*v.z,
        vals[6]*v.x + vals[7]*v.y + vals[8]*v.z
    );
  }
}; 
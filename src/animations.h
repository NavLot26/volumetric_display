#pragma once
#include "color.h"
#include "manager.h"
#include "solid.h"
#include "particles.h"

void rocket(struct AnimationsManager *manager, Color *world) {
    ParticleManager fire;
    init_particles(&fire, 0.75, 0.0125, color565(255, 0, 0), 4);
    Solid rocket;
    init_model(&rocket, "/rocket.vox");
    rocket.pos = Vec(0, 0, 20);
    
    Vec last_pos = rocket.pos + Vec(0, 0, -1); 
    while (1) {
        if (handle_animation_background(manager)) break;

        erase_solid(&rocket, world);
        
        {// chat gpt cool rotation animation
            float t = manager->last_time / 1000000.0f;
            float rx = 0.8f * sinf(t * 0.37f);
            float ry = 1.1f * sinf(t * 0.53f);
            float rz = 0.6f * sinf(t * 0.71f);
            rocket.pos = Mat::rot_x(rx * manager->dt) *
                        Mat::rot_y(ry * manager->dt) *
                        Mat::rot_z(rz * manager->dt) *
                        rocket.pos;
        }
        rocket.up = (rocket.pos - last_pos).norm(); // up is based on movement
        last_pos = rocket.pos;
        
        Vec ref = fabsf(rocket.up.y) < 0.9f ? Vec(0, 1, 0) : Vec(1, 0, 0);
        rocket.forward = rocket.up.cross(ref).norm();
        
        render_solid(&rocket, world);

        erase_particles(&fire, world);
        emit_particles(&fire, manager->dt, rocket.pos + (rocket.up * -13), 3,  rocket.up * -16, M_PI/6);
        update_particles(&fire, manager->dt);
        render_particles(&fire, world);
    }


    destroy_particles(&fire);
    destroy_solid(&rocket);
}

void dino(struct AnimationsManager *manager, Color *world) {
    Solid dino;
    init_model(&dino, "/dino.vox");
    while (1) {
        if (handle_animation_background(manager)) break;
        
        erase_solid(&dino, world);
        
        dino.forward = Mat::rot_z(M_PI * manager->dt) * dino.forward;

        render_solid(&dino, world);
    }

    destroy_solid(&dino);
}

void planet(struct AnimationsManager *manager, Color *world) {
    Solid planet; 
    init_model(&planet, "/planet.vox"); 
    Solid ring; 
    init_model(&ring, "/ring.vox"); 

    render_solid(&planet, world); 
    Mat rot = Mat::rot_x(M_PI/4); 
    ring.up = rot * ring.up; 
    ring.forward = rot * ring.forward; 
    render_solid(&ring, world); 

    struct Comet {
        ParticleManager manager; 
        Vec last_pos; 
        Vec pos; 
        float x_rot, y_rot, z_rot; 

    } comets[10]; 

    for (int i = 0; i < 10; ++i) {
        init_particles(&comets[i].manager, 2, 0.1, color565(255, 0, 0), 3); 
        comets[i].pos = Vec((float)random(-1000, 1001) / 1000.0f, (float)random(-1000, 1001) / 1000.0f, (float)random(-1000, 1001) / 1000.0f).norm() * (26 + ((random(1000000) / 1000000.0f) * (30 - 26))); 
        comets[i].last_pos = Vec(0, 0, 0); 
        comets[i].x_rot = (float)random(-1000, 1001) / 1000.0f;
        comets[i].y_rot = (float)random(-1000, 1001) / 1000.0f;
        comets[i].z_rot = (float)random(-1000, 1001) / 1000.0f;
    }

    while (1) {
        if (handle_animation_background(manager)) break;

        for (int i = 0; i < 10; ++i) {
            // update position
            comets[i].last_pos = comets[i].pos; 
            comets[i].pos = Mat::rot_x(comets[i].x_rot * manager->dt) * Mat::rot_y(comets[i].y_rot * manager->dt) * Mat::rot_z(comets[i].z_rot * manager->dt) * comets[i].pos; 
            
            // update particle trail 
            erase_particles(&comets[i].manager, world); 
            emit_particles(&comets[i].manager, manager->dt, comets[i].pos, 0.01, (comets[i].last_pos - comets[i].pos).norm() * 0.01, M_PI/15); 
            update_particles(&comets[i].manager, manager->dt); 
            render_particles(&comets[i].manager, world);
        }
    }

    destroy_solid(&planet); 
    destroy_solid(&ring); 

    for (int i = 0; i < 10; ++i) destroy_particles(&comets[i].manager); 
}

void hello(struct AnimationsManager *manager, Color *world) {
    Solid hello; 
    init_model(&hello, "/hello.vox"); 
    hello.forward = Mat::rot_x(-M_PI/2) * hello.forward; 
    hello.up = Mat::rot_x(-M_PI/2) * hello.up; 

    hello.forward = Mat::rot_z(M_PI) * hello.forward; 
    hello.up = Mat::rot_z(M_PI) * hello.up; 

    render_solid(&hello, world); 

    while (1) {
        if (handle_animation_background(manager)) break;
    }

    destroy_solid(&hello); 
}

void cube(struct AnimationsManager *manager, Color *world) {
    Solid cube; 
    init_cube(&cube, 32, 4); 

    while (1) {
        if (handle_animation_background(manager)) break;

        erase_solid(&cube, world); 

        cube.forward= Mat::rot_x(M_PI/2 * manager->dt) * Mat::rot_y(M_PI/3 * manager->dt) * Mat::rot_z(M_PI/4 * manager->dt) * cube.forward;
        cube.up= Mat::rot_x(M_PI/2 * manager->dt) * Mat::rot_y(M_PI/3 * manager->dt) * Mat::rot_z(M_PI/4 * manager->dt) * cube.up;
        

        render_solid(&cube, world); 


    }

    destroy_solid(&cube); 
}

void fireworks(struct AnimationsManager *manager, Color *world) {
    float launch_timer = 0; 
    unsigned next_i = 0; 

    struct Firework {
        Vec pos; 
        Vec target; 
        ParticleManager trail; 
        ParticleManager explosion; 
        enum State {Ground, Launched, Exploded} state; 
    } fireworks[4]; 

    // just set color to 0 for now, we will reset it on launch 
    for (int i = 0; i < 4; ++i) {
        init_particles(&fireworks[i].trail, 2, 0.05, 0, 2); 
        init_explosion(&fireworks[i].explosion, 1, 100, 0, 4);
        fireworks[i].state = Firework::State::Ground; 
    }

    while (1) {
        if (handle_animation_background(manager)) break; 

        launch_timer += manager->dt; 
        if (launch_timer >= 1.0) {
            launch_timer -= 1.0; 

            fireworks[next_i].pos = Vec(0, 0, -32); 
            fireworks[next_i].target = Vec(((float)random(0, 2000001) / 1000000.0f) - 1.0f, ((float)random(0, 2000001) / 1000000.0f) - 1.0f, ((float)random(0, 2000001) / 1000000.0f) - 1.0f) * 16; 
            
            // set the trail to have no size so that it is not rendered
            for (int i = 0; i < fireworks[next_i].trail.num; ++i) fireworks[next_i].trail.particles[i].size = 0; 

            Color color = color565(random(0, 3) == 0 ? 0 : random(0, 2) ? 128 : 255, random(0, 3) == 0 ? 0 : random(0, 2) ? 128 : 255, random(0, 3) == 0 ? 0 : random(0, 2) ? 128 : 255);
            fireworks[next_i].trail.color = color; 
            fireworks[next_i].explosion.color = color; 

            fireworks[next_i].state = Firework::State::Launched; 

            next_i = (next_i + 1) % 4; 
        }
        
        // update and render all not grounded fireworks
        for (int i = 0; i < 4; ++i) if (fireworks[i].state != Firework::State::Ground) {
            
            // if reached target, explode 
            if ((fireworks[i].target - fireworks[i].pos).mag() < 1 && fireworks[i].state == Firework::State::Launched) {
                fireworks[i].state = Firework::State::Exploded; 
                erase_particles(&fireworks[i].trail, world); 
                explode_particles(&fireworks[i].explosion, fireworks[i].pos, 16, 24); 
            }

            // if launched, update and render trail particles 
            if (fireworks[i].state == Firework::State::Launched) {
                fireworks[i].pos = fireworks[i].pos + (fireworks[i].target - fireworks[i].pos).norm() * 16 * manager->dt; 
                
                erase_particles(&fireworks[i].trail, world); 
                emit_particles(&fireworks[i].trail, manager->dt, fireworks[i].pos, 0.1, fireworks[i].pos.norm() * 0.1, 0.1); 
                update_particles(&fireworks[i].trail, manager->dt);
                render_particles(&fireworks[i].trail, world); 
            }

            // if exploding, update and render the explosion
            else if (fireworks[i].state == Firework::State::Exploded) {
                erase_particles(&fireworks[i].explosion, world); 
                update_particles(&fireworks[i].explosion, manager->dt); 
                render_particles(&fireworks[i].explosion, world);

                if (fireworks[i].explosion.particles[0].size < 0.5) {
                    fireworks[i].state = Firework::State::Ground; 
                    erase_particles(&fireworks[i].explosion, world); 
                }
            }
        }
    }
}

void plane(struct AnimationsManager *manager, Color *world) {
    Solid plane; 
    init_model(&plane, "/plane.vox"); 
    plane.pos = Vec(0, 10, 0);
    
    Vec last_pos = plane.pos + Vec(0, 0, -1); 

    ParticleManager jet1; 
    init_particles(&jet1, 3, 0.01, color565(255, 0, 0), 3); 
    ParticleManager jet2; 
    init_particles(&jet2, 3, 0.01, color565(255, 0, 0), 3); 

    while (1) {
        if (handle_animation_background(manager)) break;

        erase_solid(&plane, world); 

        plane.up = Mat::rot_y(M_PI/2 * manager->dt) * plane.up; 

        render_solid(&plane, world); 


        Vec right = plane.up.cross(plane.forward); 
        erase_particles(&jet1, world);
        emit_particles(&jet1, manager->dt, plane.pos + (plane.forward * -10) + (right * 10) + (plane.up * -3), 2, plane.forward * -16, M_PI/12);  
        update_particles(&jet1, manager->dt);
        render_particles(&jet1, world); 

        erase_particles(&jet2, world);
        emit_particles(&jet2, manager->dt, plane.pos + (plane.forward * -10) + (right * -10) + (plane.up * -3), 2, plane.forward * -16, M_PI/12);  
        update_particles(&jet2, manager->dt);
        render_particles(&jet2, world); 
    }

    destroy_solid(&plane); 
    destroy_particles(&jet1); 
    destroy_particles(&jet2); 
}

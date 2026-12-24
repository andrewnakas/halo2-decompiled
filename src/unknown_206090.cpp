// @flags /O2 /Oi /arch:SSE /Gr
/* UNKNOWN_206090.CPP: a vehicle's physics step: the forces of its anti-gravity points and its friction points */

#include "unknown_11c920.h"
#include "globals.h"
#include "data_array.h"
#include "unknown_0259d0.h"
#include "unknown_1cec30.h"
#include "unknown_1eb550.h"
#include "impacts.h"
#include "unknown_2055f0.h"
#include "unknown_181a10.h"
#include "vehicle_ray.h"
#include "normalize3d.h"
#include "vector_products.h"
#include "vector_split.h"
#include "interpolate_linear.h"
#include "game_time_step.h"
#include <math.h>

#define MIN(a, b) ((a) > (b) ? (b) : (a))
#define MAX(a, b) ((a) > (b) ? (a) : (b))
#define PIN(value, minimum, maximum) ((value) < (minimum) ? (minimum) : ((value) > (maximum) ? (maximum) : (value)))
#define ABSOLUTE(n) ((n) >= 0.0f ? (n) : 0.0f - (n))
#define IMPACT_GET(index) (&((s_impact *)g_51ebfc->data)[(index) & 0xffff])
#define NUMBEROF(array) (sizeof(array) / sizeof((array)[0]))

/* an anti-gravity point of the physics definition (0x4c bytes) */
struct s_hover_point_definition
{
	long name;
	dword flags;
	real strength;
	real offset;
	real height;
	real damping;
	real slope_full;
	real slope_none;
	real radius;
	byte unknown24[0x4c - 0x24];
};

struct s_friction_point_flags
{
	dword bit0 : 1;
	dword powered : 1;
	dword unknown : 30;
};

/* a friction point of the physics definition (0x4c bytes) */
struct s_friction_point_definition
{
	long name;
	s_friction_point_flags flags;
	real mass_fraction;
	real radius;
	real damaged_radius;
	byte unknown14[4];
	real sliding_speed;
	real brake_sliding_friction;
	real brake_friction;
	real brake_sliding_speed;
	byte unknown28[0x40 - 0x28];
	c_type_47f957 material;
	byte unknown42[0x4c - 0x42];
};

/* the physics part of the vehicle's definition */
struct s_hover_definition
{
	dword flags;
	real ground_friction;
	real ground_depth;
	real ground_damping;
	real ground_sliding_friction;
	real slope_full;
	real slope_none;
	byte unknown1c[0x2c - 0x1c];
	real bank_lift;
	real bank_scale;
	byte unknown34[8];
	long point_count;
	s_hover_point_definition *points;
	long contact_count;
	s_friction_point_definition *contacts;
};

/* what a point and a contact of the physics state start with */
struct s_physics_point
{
	transform4x3f matrix;
	point3f position;
	vector3f offset;
	vector3f velocity;
	vector3f force;
	vector3f torque;
};

struct s_hover_point
{
	s_physics_point base;
	byte unknown70[0x80 - 0x70];
	bool touching;
	bool active;
	byte unknown82[0x88 - 0x82];
	real side;
	byte unknown8c[4];
	vector3f lift;
	real mass;
	real wobble;
	real compression;
};
typedef char assert_hover_point_size[(sizeof(s_hover_point) == 0xa8) ? 1 : -1];

struct s_friction_point
{
	s_physics_point base;
	bool surface_moving;
	byte unknown71[3];
	vector3f surface_velocity;
	bool touching;
	bool sliding;
	bool braking;
	bool locked;
	real compression;
	real load;
	real speed;
	real slip;
	vector3f support;
	vector3f normal;
	long contact_handle;
	c_type_47f957 material;
	byte unknownb2;
	bool destroyed;
	byte unknownb4[0xd8 - 0xb4];
};
typedef char assert_friction_point_size[(sizeof(s_friction_point) == 0xd8) ? 1 : -1];

/* the vehicle's physics state (0x1890 bytes) */
struct s_vehicle_physics_state
{
	long object_index;
	s_hover_definition *definition;
	transform4x3f matrix;
	byte unknown3c[0x60 - 0x3c];
	point3f center_of_mass;
	real mass;
	real wheel_speed;
	real throttle;
	real lean;
	byte unknown7c[0x8c - 0x7c];
	real steering;
	s_hover_point points[16];
	s_friction_point contacts[16];
};

/* the object as this step reads it */
struct s_hover_object
{
	byte unknown00[0x70];
	vector3f forward;
	vector3f up;
	vector3f velocity;
	byte unknown94[0xb4 - 0x94];
	long component_index;
};

struct s_hover_object_header
{
	byte unknown00[8];
	s_hover_object *object;
};

struct s_impact
{
	byte unknown00[8];
	short reference_count;
	byte unknown0a[3];
	char unknownd;
	bool unknowne;
	byte unknown0f[0x2c - 0xf];
	c_type_47f957 material_a;
	c_type_47f957 material_b;
	byte unknown30[0xa0 - 0x30];
};
typedef char assert_impact_size[(sizeof(s_impact) == 0xa0) ? 1 : -1];

/* the bounded world a havok component queries rays against */
class c_bounded_query_world
{
public:
	bool function_182800(s_vehicle_ray *ray, long ignore_index);
};

extern s_record_pool *g_51ebfc;
extern s_record_pool *g_51ec00;
extern vector3f *g_4687bc;

long function_146650(void);
void function_ba1d0(long object_index, vector3f *linear_velocity, vector3f *angular_velocity);
real function_17c900(short function_type, real input);
real function_30bf0(vector3f *v);
real magnitude3d(vector3f const *v);
void __stdcall function_1821d0(long component_index, real scale, s_query_batch_result *results, long count);
struct s_vehicle_contact_result;
void function_207ab0(s_vehicle_physics_state *state, long index, s_vehicle_contact_result const *result);
long function_2078f0(long const *object_index, s_impact_data const *data, vector3f const *vector, real scale, bool flag);
void function_2079f0(long const *object_index, long type, bool preserve);
void impact_release(long impact_index, s_impact *impact);
void impact_set_contact_from_component(s_impact *impact);

inline s_hover_object *hover_object_get(long object_index)
{
	return ((s_hover_object_header *)g_4e0300->data)[object_index & 0xffff].object;
}

inline s_impact *impact_get(long impact_index)
{
	return &((s_impact *)g_51ebfc->data)[impact_index & 0xffff];
}

/* the value held between two limits; the same function in matched files: real_pin (src/unknown_29f5b0.cpp),
   projectile_pin_real (src/projectiles.cpp). The lift goes through it, the other clamps through PIN */
static inline real real_pin(real value, real minimum, real maximum)
{
	return value < minimum ? minimum : value > maximum ? maximum : value;
}

/* the dot product a . b; retail sums it (k + j) + i here, as shape_dot of src/unknown_1f03e0.cpp does for 0x1f0870 and
   0x1f2250. The parentheses keep that grouping */
static inline real dot3f_kj_i(vector3f const *a, vector3f const *b)
{
	return (a->k * b->k + a->j * b->j) + a->i * b->i;
}

/* whether a is an impact in use between the same two materials as b; 0x228f30 (src/impacts.cpp) asks the same four things of
   the impacts in its list, in another order */
static inline bool impact_touching_match(s_impact const *a, s_impact const *b)
{
	return a->unknownd != NONE && !a->unknowne &&
		a->material_a == c_type_47f957(b->material_a) && a->material_b == c_type_47f957(b->material_b);
}

/* MATCH-ONLY: copies of the shared vector helpers (unknown_0259d0.h, vector_products.h, vector_split.h, normalize3d.h). Each does the
   same as the shared one, but some of its intermediate values have names. The compiler numbers these names, and the numbers decide in
   which order it takes the operands of sums and products. Which call takes which copy was found by a search over this numbering; the
   texts of the original are not known. In the shared headers they would cost matched functions (vector3f_scale alone 57) */

/* the dot product a . b; the sum of the j and k products named */
static inline real dot3f_named(vector3f const *a, vector3f const *b)
{
	real result = a->j * b->j + a->k * b->k;
	result += a->i * b->i;
	return result;
}

/* v scaled by s; the components of v named */
static __inline vector3f *vector3f_scale_inputs_named(vector3f const *v, real s, vector3f *result)
{
	real i = v->i;
	result->i = i * s;
	real j = v->j;
	result->j = s * j;
	real k = v->k;
	result->k = s * k;
	return result;
}

/* v scaled by s; the components of v and the products named */
static __inline vector3f *vector3f_scale_all_named(vector3f const *v, real s, vector3f *result)
{
	real i = v->i;
	real scaled_i = i * s;
	result->i = scaled_i;
	real j = v->j;
	real scaled_j = s * j;
	result->j = scaled_j;
	real k = v->k;
	real scaled_k = s * k;
	result->k = scaled_k;
	return result;
}

/* the vector from p0 to p1; the differences named */
static inline void vector3d_from_points3d_named(point3f const *p0, point3f const *p1, vector3f *out)
{
	real i = p1->x - p0->x;
	out->i = i;
	real j = p1->y - p0->y;
	out->j = j;
	real k = p1->z - p0->z;
	out->k = k;
}

/* the cross product a x b, stored through vector3f_assign */
static inline void cross3f_staged_assigned(vector3f const *a, vector3f const *b, vector3f *result)
{
	real k = a->i * b->j - a->j * b->i;
	real j = a->k * b->i - a->i * b->k;
	real i = a->j * b->k - a->k * b->j;

	vector3f_assign(result, i, j, k);
}

/* a + b * scale; the products and the sums named */
static __forceinline void vector3f_add_scaled_all_named(vector3f const *a, vector3f const *b, real scale, vector3f *result)
{
	real x = b->i * scale;
	real i = a->i + x;
	result->i = i;
	real y = b->j * scale;
	real j = a->j + y;
	result->j = j;
	real z = b->k * scale;
	real k = a->k + z;
	result->k = k;
}

/* the sum a + b, as a + b * 1 */
static __forceinline void vector3f_add_by_scale(vector3f const *a, vector3f const *b, vector3f *result)
{
	vector3f_add_scaled(a, b, 1.0f, result);
}

/* the sum a + b; the sums named */
static __forceinline void vector3f_add_named(vector3f const *a, vector3f const *b, vector3f *result)
{
	real i = a->i + b->i;
	result->i = i;
	real j = a->j + b->j;
	result->j = j;
	real k = a->k + b->k;
	result->k = k;
}

/* the sum a + b, as a + b * 1 */
static __forceinline void vector3f_add_by_scale_named(vector3f const *a, vector3f const *b, vector3f *result)
{
	vector3f_add_scaled_all_named(a, b, 1.0f, result);
}

/* point + vector * t; the sums named */
static inline void point_offset_along_vector_named(point3f const *point, vector3f const *vector, real t, point3f *result)
{
	real x = vector->i * t + point->x;
	result->x = x;
	real y = vector->j * t + point->y;
	result->y = y;
	real z = vector->k * t + point->z;
	result->z = z;
}

/* the vector taken apart along the unit normal, as vector3f_split_by_normal does it, through the copies above */
static inline void vector3f_split_by_normal_named(vector3f const *vector, vector3f const *normal, vector3f *rest,
	vector3f *along)
{
	real distance = basis_dot_xzy(vector, normal);
	vector3f_scale_inputs_named(normal, distance, along);
	vector3f_assign(rest, vector->i - along->i, vector->j - along->j, vector->k - along->k);
}

/* normalize3d through the copies above */
static __inline real normalize3d_named(vector3f *v)
{
	real m = (real)sqrt(dot3f_named(v, v));
	if (!(fabs(m) < 0.0001f))
		vector3f_scale_inputs_named(v, 1.f / m, v);
	else
		m = 0.f;
	return m;
}

/* normalize3d for the direction of the slip. A text of its own because retail adds the squares of this vector i, k, then j, and those of
   the other two k, j, then i */
static __inline real normalize_direction(vector3f *v)
{
	real m = (real)sqrt((v->i * v->i + v->k * v->k) + v->j * v->j);
	if (!(fabs(m) < 0.0001f))
		vector3f_scale_all_named(v, 1.f / m, v);
	else
		m = 0.f;
	return m;
}

// @retail 0x206090
bool __stdcall function_206090(s_vehicle_physics_state *state, vector3f *linear, vector3f *angular)
{
	s_hover_object *object = hover_object_get(state->object_index);
	s_hover_definition *definition = state->definition;
	s_havok_component *component = havok_component_get(object->component_index);
	vector3f linear_velocity, angular_velocity;

	function_ba1d0(state->object_index, &linear_velocity, &angular_velocity);
	*linear = *g_4687a4;
	*angular = *g_4687a4;
	for (long i = 0; i < definition->point_count; i++)
	{
		s_hover_point *point = &state->points[i];
		s_hover_point_definition *point_definition = &definition->points[i];

		vector3d_from_points3d_named(&state->center_of_mass, &point->base.position, &point->base.offset);
		cross3f_staged(&angular_velocity, &point->base.offset, &point->base.velocity);
		vector3f_add_named(&linear_velocity, &point->base.velocity, &point->base.velocity);

		/* the lift at this point. The block is there for the match: `ray` must not be in scope where point_definition gets its
		   value, else the loads through that pointer come in another order (0x28d, 0x292) */
		{
			real radius = point_definition->radius;
			real side = point->side;
			real height = point_definition->height;
			real bank = PIN(definition->bank_scale * state->steering * 0.31830987f, -1.0f, 1.0f);
			bank = (state->throttle >= 0.0f ? -1.0f : 1.0f) * bank;
			real lean = 0.0f - state->lean * side;
			bank = (bank * bank) * (real)(bank != 0.0f ? (bank < 0.0f ? -1 : 1) : 0) * side;
			real tip = ABSOLUTE(lean) > ABSOLUTE(bank) ? lean : bank;
			tip = tip > 0.0f ? real_pin(tip - 0.1f, 0.0f, 1.0f) : real_pin(tip + 0.1f, -1.0f, 0.0f);
			/* the scale is written out for both, not named: for the match */
			radius *= definition->bank_lift * tip + 1.0f;
			height *= definition->bank_lift * tip + 1.0f;
			s_vehicle_ray ray;

			vector3f_scale_all_named(g_4687bc, radius + height, &ray.vector);
			ray.point = point->base.position;
			if (point->active)
			{
				if (object->component_index != NONE)
				{
					s_havok_component *world_component = havok_component_get(object->component_index);

					if (TEST_FIELD_BIT(world_component->flag5) && world_component->unknown9c &&
						((c_bounded_query_world *)world_component->unknown9c)->function_182800(&ray, NONE))
					{
						real distance = (radius + height) * ray.t - radius;
						real full = point_definition->slope_full;
						real none = point_definition->slope_none;
						real tilt;
						real slope = point->base.matrix.up.k;

						if (((full - none) >= 0.0f ? (full - none) : -(full - none)) < 0.001f ||
							((none - full) >= 0.0f ? (none - full) : -(none - full)) < 0.001f)
						{
							if (slope <= none)
								tilt = 0.0f;
							else
								tilt = 1.0f;
						}
						else if (full > none)
						{
							if (slope <= none)
								tilt = 0.0f;
							else if (slope >= full)
								tilt = 1.0f;
							else
								tilt = (slope - none) / (full - none);
						}
						else
						{
							if (slope <= full)
								tilt = 1.0f;
							else if (slope >= none)
								tilt = 0.0f;
							else
								tilt = (none - slope) / (none - full);
						}
						real compression = distance > 0.0f ? 1.0f - distance / height : 1.0f;
						real force = (g_51e9c4->unknown0 * compression * compression - point_definition->damping * dot3f_kj_i(&point->base.velocity, &ray.normal)) *
							point->mass * point_definition->strength * state->mass * tilt;
						if (point->wobble > 0.0f)
						{
							real phase = (((i + 1) / definition->point_count) * 0.10000002384185791f + 0.9f) *
								g_510c54->game_time * component_time_step() * 0.3f;
							phase += i * 42.0f;
							force *= 1.0f - point->wobble * (function_17c900(8, phase) * 0.55f + 0.45f);
						}
						vector3f_add_scaled(&point->lift, &ray.normal, force, &point->lift);
						point->touching = true;
						point->compression = compression;
					}
				}
			}
		}
		vector3f_add_by_scale(&point->base.force, &point->lift, &point->base.force);
		cross3f_staged(&point->base.offset, &point->base.force, &point->base.torque);
		vector3f_add_by_scale(linear, &point->base.force, linear);
		vector3f_add_by_scale(angular, &point->base.torque, angular);
	}
	long gripping_count = 0, contact_count = 0, found_count = 0;
	bool on_surface = false;
	long found[32];
	s_query_batch_result results[16];

	if (definition->contact_count > 0)
		function_1821d0(object->component_index, definition->slope_none, results, definition->contact_count);
	for (long i = 0; i < definition->contact_count; i++)
	{
		s_friction_point *contact = &state->contacts[i];

		if (!contact->destroyed)
		{
			s_friction_point_definition *contact_definition = &definition->contacts[i];
			bool powered = TEST_FIELD_BIT(contact_definition->flags.powered);
			vector3f friction = *g_4687a4;
			s_query_batch_result *result = &results[i];
			vector3d_from_points3d(&state->center_of_mass, &contact->base.position, &contact->base.offset);
			contact_count++;
			cross3f_staged_assigned(&angular_velocity, &contact->base.offset, &contact->base.velocity);
			vector3f_add_by_scale(&linear_velocity, &contact->base.velocity, &contact->base.velocity);
			function_207ab0(state, i, (s_vehicle_contact_result const *)result);
			if (contact->surface_moving)
			{
				vector3d_from_points3d_named((point3f const *)&contact->surface_velocity, (point3f const *)&contact->base.velocity, &contact->base.velocity);
				on_surface = true;
			}
			if (contact->compression > 0.0001f)
			{
				real normal_speed = dot3f_named(&contact->base.velocity, &contact->normal);
				vector3f direction = *g_4687b0;

				contact->load = (contact->compression * (g_51e9c4->unknown0 / definition->ground_depth) -
					definition->ground_damping * normal_speed) * state->mass;
				vector3f_scale_inputs_named(&contact->normal, contact->load, &contact->support);
				if (result->index != NONE && contact->load > g_45dbd8)
				{
					s_havok_component *other = havok_component_get(result->index);
					long body_index = result->other_index;
					if (!havok_component_rigid_body_get(body_index, other)->m_fixed && !other->rigid_body_keyframed(body_index))
					{
						real push_speed = g_510c54->field_2_3 * normal_speed;
						hkRigidBody *rigid_body = havok_component_rigid_body_get(body_index, other);
						real body_mass = MAX(1.0f, rigid_body->m_motion->getMass());
						real mass_maximum = state->mass * 16.0f;
						real mass = PIN(body_mass, state->mass * 0.0625f, mass_maximum);
						real push = (contact->normal.k + 1.0f) * 0.5f;
						push = push / mass * contact->load;
						push *= push;
						push = MIN(push, MAX(8.0f, push_speed));
						vector3f change;
						push *= component_time_step();
						vector3f_scale_inputs_named(&contact->normal, push * -1.0f, &change);
						other->rigid_body_linear_velocity_change(body_index, &change);
					}
				}
				vector3f forward;
				vector3f projected_forward;
				real forward_dot = dot3f_named(&contact->base.matrix.forward, &contact->normal);
				vector3f_scale_inputs_named(&contact->normal, forward_dot, &projected_forward);
				vector3d_from_points3d((point3f const *)&projected_forward, (point3f const *)&contact->base.matrix.forward, &forward);
				if (normalize3d_named(&forward) != g_45dbd8)
				{
					vector3f slide;
					vector3f along;
					vector3f slip;

					slide = contact->base.velocity;
					along = contact->normal;
					real into = dot3f_named(&contact->base.velocity, &contact->normal);
					vector3f_scale_inputs_named(&along, into, &along);
					vector3d_from_points3d_named((point3f const *)&along, (point3f const *)&contact->base.velocity, &slide);
					vector3f rolling;
					if (powered)
					{
						vector3f_scale_inputs_named(&forward, -contact->speed, &rolling);
						vector3f_add_by_scale_named(&slide, &rolling, &slip);
					}
					else
					{
						real rolling_speed = dot3f_named(&slide, &forward);

						vector3f_scale_inputs_named(&forward, rolling_speed, &rolling);
						vector3d_from_points3d((point3f const *)&rolling, (point3f const *)&slide, &slip);
						contact->speed = (real)sqrt(dot3f_named(&rolling, &rolling)) * (dot3f_named(&rolling, &forward) > 0.0f ? 1.0f : -1.0f);
					}
					real speed = magnitude3d(&slip);

					contact->slip = speed;
					bool stopping = contact->braking || contact->locked;
					real sliding_friction = contact->braking ? contact_definition->brake_sliding_friction : definition->ground_sliding_friction;
					real sliding_speed = contact->braking ? contact_definition->brake_sliding_speed : contact_definition->sliding_speed;
					real still_friction = contact->braking ? contact_definition->brake_friction : definition->ground_friction;
					real motion_speed = stopping ? magnitude3d(&slide) : speed;
					vector3f const *motion = stopping ? &slide : &slip;
					real slope = PIN((definition->slope_full - contact->normal.k) / (definition->slope_full - definition->slope_none), 0.0f, 1.0f);
					real grip = 1.0f - slope;
					bool sliding = motion_speed > sliding_speed;
					if (sliding)
					{
						real coefficient = (real)sqrt(sliding_friction * 0.9f);
						vector3f heading;
						heading.i = motion->i;
						heading.j = motion->j;
						heading.k = motion->k;
						normalize3d_named(&heading);
						vector3f_scale_inputs_named(&heading, 0.0f - (contact_definition->mass_fraction * coefficient * grip) * contact->load, &friction);
					}
					else
					{
						still_friction = (real)sqrt(still_friction * 0.9f);
						vector3f_scale_inputs_named(motion, -((still_friction * contact_definition->mass_fraction * component_time_step() * grip) * contact->load), &friction);
					}
					if (sliding)
						contact->sliding = true;
					else
						gripping_count++;
					copy_vector(&direction, &slip);
				}
				contact->touching = true;
				if (contact_definition->radius > 0.0001f && contact->normal.k > definition->slope_none)
				{
					real excess = contact->slip - contact_definition->sliding_speed;
					real strength = MAX(0.0f, excess);
					if (normalize_direction(&direction) == 0.0f)
						direction = *g_4687b0;
					point3f position;
					point_offset_along_vector_named(&contact->base.position, &contact->normal, 0.0f - (contact_definition->radius - contact->compression - 0.0001f), &position);
					s_impact_data data;
					impact_data_set(&data, false, object->component_index, 0, contact_definition->material, NONE, NONE,
						contact->material, &position, &contact->normal, i, NULL);
					function_2078f0(&state->object_index, &data, &direction, strength, contact->braking || contact->locked);
					data.unknown38 = true;
					long impact_index = function_2078f0(&state->object_index, &data, &direction, strength, contact->braking || contact->locked);
					if (impact_index != NONE)
					{
						bool known = false;
						for (long k = 0; k < found_count; k++)
						{
							if (found[k] == impact_index)
							{
								known = true;
								break;
							}
						}
						if (!known && (dword)found_count < 32)
							found[found_count++] = impact_index;
					}
				}
			}
			else
			{
				function_2079f0(&state->object_index, i, false);
				/* the second call does nothing (`preserve` is true): it is inferred from the two alignment pads that retail has behind
				   these calls and from the other arm, which calls 0x2078f0 with false and then with true; another text that leaves both
				   pads may replace it */
				function_2079f0(&state->object_index, i, true);
			}
			vector3f_add_by_scale(&contact->base.force, &contact->support, &contact->base.force);
			vector3f_add_by_scale(&friction, &contact->base.force, &contact->base.force);
			/* the torque offset x force written out here, through cross3f_staged at the points above: for the match, the code is the same */
			vector3f_assign(&contact->base.torque,
				contact->base.offset.j * contact->base.force.k - contact->base.offset.k * contact->base.force.j,
				contact->base.offset.k * contact->base.force.i - contact->base.offset.i * contact->base.force.k,
				contact->base.offset.i * contact->base.force.j - contact->base.offset.j * contact->base.force.i);
			vector3f_add_by_scale(linear, &contact->base.force, linear);
			vector3f_add_by_scale_named(angular, &contact->base.torque, angular);

			if (powered && contact->touching)
			{
				vector3f side;
				vector3f drive;

				vector3f_split_by_normal_named(&friction, &contact->base.matrix.forward, &side, &drive);
				real drive_force = (real)sqrt((drive.i * drive.i + drive.j * drive.j + drive.k * drive.k));
				if (dot3f_named(&contact->base.matrix.forward, &friction) > g_45dbd8)
					state->wheel_speed -= drive_force;
				else
					state->wheel_speed += drive_force;
			}
		}
		else
		{
			function_2079f0(&state->object_index, i, false);
			/* the second call does nothing (`preserve` is true): it is inferred from the two alignment pads that retail has behind
			   these calls and from the other arm, which calls 0x2078f0 with false and then with true; another text that leaves both
			   pads may replace it */
			function_2079f0(&state->object_index, i, true);
		}
	}
	for (long i = 0; i < (component->unknown20 == NONE ? 0 : havok_impact_list_get(component->unknown20)->count); i++)
	{
		long impact_index = havok_impact_list_get(component->unknown20)->impact_indices[i];
		s_impact *impact = IMPACT_GET(impact_index);

		if (impact->unknowne)
		{
			bool active = false;

			for (long k = 0; k < found_count; k++)
			{
				if (found[k] == impact_index)
				{
					long j = 0;
					/* the list is read again in the test, not kept: for the match */
					for (; j < (component->unknown20 == NONE ? 0 : havok_impact_list_get(component->unknown20)->count); j++)
					{
						long other_index = havok_impact_list_get(component->unknown20)->impact_indices[j];
						s_impact *other = IMPACT_GET(other_index);

						if (impact_touching_match(other, impact))
						{
							active = true;
							break;
						}
					}
				}
			}
			if (active)
				impact_set_contact_from_component(impact);
			else
			{
				while (impact->reference_count > 0)
					impact_release(impact_index, impact);
			}
		}
	}
	return !on_surface && definition->contact_count && gripping_count > (contact_count >> 1) &&
		state->matrix.up.k > definition->slope_none;
}

#ifdef GSK_PREAMBLE
textures = 2;
acs_equals_ccs = false;
acs_premultiplied = true;

graphene_rect_t bounds;
graphene_rect_t child_rect;
guint32 order_x;
guint32 order_y;
guint32 target_x;
guint32 target_y;
float divisor;
float bias;
guint32 repeat;
graphene_size_t kernel_unit;

variation: gboolean preserve_alpha;
#endif /* GSK_PREAMBLE */

#include "gskgpuconvolutioninstance.glsl"

PASS(0) vec2 _pos;
PASS_FLAT(1) Rect _bounds;
PASS_FLAT(2) Rect _child_rect;
PASS_FLAT(3) uint _order_x;
PASS_FLAT(4) uint _order_y;
PASS_FLAT(5) uint _target_x;
PASS_FLAT(6) uint _target_y;
PASS_FLAT(7) float _divisor;
PASS_FLAT(8) float _bias;
PASS_FLAT(9) uint _repeat;
PASS_FLAT(10) vec2 _kernel_unit;


#ifdef GSK_VERTEX_SHADER

void
run (out vec2 pos)
{
  Rect b = rect_from_gsk (in_bounds);

  pos = rect_get_position (b);

  _pos = pos;
  _bounds = b;
  _child_rect = rect_from_gsk (in_child_rect);
  _order_x = in_order_x;
  _order_y = in_order_y;
  _target_x = in_target_x;
  _target_y = in_target_y;
  _divisor = in_divisor;
  _bias = in_bias;
  _repeat = in_repeat;
  _kernel_unit = in_kernel_unit;
  if (_kernel_unit.x == 0.0)
    _kernel_unit.x = 1.0;
  if (_kernel_unit.y == 0.0)
    _kernel_unit.y = 1.0;
}

#endif



#ifdef GSK_FRAGMENT_SHADER

vec4
sample_child (vec2 sample_pos)
{
  if (_repeat == 1u)
    {
      /* pad: clamp to child rect */
      vec2 lo = rect_bounds (_child_rect).xy;
      vec2 hi = lo + rect_bounds (_child_rect).zw - vec2 (1.0) / GSK_GLOBAL_SCALE;
      sample_pos = clamp (sample_pos, lo, hi);
      return texture (GSK_TEXTURE1, rect_get_coord (_child_rect, sample_pos));
    }
  else if (_repeat == 2u)
    {
      /* repeat */
      vec2 origin = rect_bounds (_child_rect).xy;
      vec2 size = rect_bounds (_child_rect).zw;
      sample_pos = origin + mod (sample_pos - origin, size);
      return texture (GSK_TEXTURE1, rect_get_coord (_child_rect, sample_pos));
    }
  else
    {
      /* none: transparent outside */
      vec4 b = rect_bounds (_child_rect);
      if (sample_pos.x >= b.x && sample_pos.x < b.z &&
          sample_pos.y >= b.y && sample_pos.y < b.w)
        return texture (GSK_TEXTURE1, rect_get_coord (_child_rect, sample_pos));
      else
        return vec4 (0.0);
    }
}

void
run (out vec4 color,
     out vec2 position)
{
  float alpha = rect_coverage (_bounds, _pos);

  vec4 sum = vec4 (0.0);
  float orig_a = 0.0;

  for (uint ky = 0u; ky < _order_y; ky++)
    {
      for (uint kx = 0u; kx < _order_x; kx++)
        {
          uint kernel_idx = (_order_y - 1u - ky) * _order_x + (_order_x - 1u - kx);
          float weight = texelFetch (GSK_TEXTURE0, ivec2 (int (kernel_idx), 0), 0).r;

          vec2 offset = vec2 (float (kx) - float (_target_x),
                              float (ky) - float (_target_y)) * _kernel_unit / GSK_GLOBAL_SCALE;

          vec4 s = alt_color_from_output (sample_child (_pos + offset));

          if (VARIATION_PRESERVE_ALPHA)
            s = color_unpremultiply (s);

          if (kx == _target_x && ky == _target_y)
            orig_a = s.a;

          sum += weight * s;
        }
    }

  if (VARIATION_PRESERVE_ALPHA)
    color.a = orig_a;
  else
    color.a = sum.a / _divisor + _bias;

  color.rgb = sum.rgb / vec3 (_divisor) + vec3 (_bias) * color.a;

  if (!VARIATION_PRESERVE_ALPHA)
    color_unpremultiply (color);

  color = clamp (color, vec4 (0.0), vec4 (1.0));

  color = output_color_from_alt (color);
  color = output_color_alpha (color, alpha);
  position = _pos;
}

#endif

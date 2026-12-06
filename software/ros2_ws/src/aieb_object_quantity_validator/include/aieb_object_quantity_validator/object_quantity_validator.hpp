#ifndef AIEB_OBJECT_QUANTITY_VALIDATOR__OBJECT_QUANTITY_VALIDATOR_HPP_
#define AIEB_OBJECT_QUANTITY_VALIDATOR__OBJECT_QUANTITY_VALIDATOR_HPP_

#include <string>

#include "vision_msgs/msg/detection3_d_array.hpp"

namespace aieb_object_quantity_validator
{

class ObjectQuantityValidator
{
public:
  bool validate(
    const vision_msgs::msg::Detection3DArray & message,
    std::string & status) const;
};

}  // namespace aieb_object_quantity_validator

#endif

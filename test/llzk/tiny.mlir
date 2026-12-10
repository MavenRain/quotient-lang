module attributes {llzk.lang = "quotient-lang", llzk.main = !struct.type<@Main>} {
  struct.def @Main {
    struct.member @o0 : !felt.type<"bn254"> {llzk.pub}
    struct.member @o1 : !felt.type<"bn254"> {llzk.pub}
    function.def @compute(%x0: !felt.type<"bn254"> {llzk.pub}, %x1: !felt.type<"bn254"> {llzk.pub}, %w0: !felt.type<"bn254">, %w1: !felt.type<"bn254">) -> !struct.type<@Main> {
      %self = struct.new : !struct.type<@Main>
      %0 = felt.const 11 : !felt.type<"bn254">
      %1 = felt.mul %x0, %w0 : !felt.type<"bn254">, !felt.type<"bn254">
      %2 = felt.add %1, %0 : !felt.type<"bn254">, !felt.type<"bn254">
      %3 = felt.sub %2, %x1 : !felt.type<"bn254">, !felt.type<"bn254">
      %4 = felt.mul %x1, %w1 : !felt.type<"bn254">, !felt.type<"bn254">
      struct.writem %self[@o0] = %3 : !struct.type<@Main>, !felt.type<"bn254">
      struct.writem %self[@o1] = %4 : !struct.type<@Main>, !felt.type<"bn254">
      function.return %self : !struct.type<@Main>
    }
    function.def @constrain(%self: !struct.type<@Main>, %x0: !felt.type<"bn254"> {llzk.pub}, %x1: !felt.type<"bn254"> {llzk.pub}, %w0: !felt.type<"bn254">, %w1: !felt.type<"bn254">) {
      %0 = felt.const 11 : !felt.type<"bn254">
      %1 = felt.mul %x0, %w0 : !felt.type<"bn254">, !felt.type<"bn254">
      %2 = felt.add %1, %0 : !felt.type<"bn254">, !felt.type<"bn254">
      %3 = felt.sub %2, %x1 : !felt.type<"bn254">, !felt.type<"bn254">
      %4 = felt.mul %x1, %w1 : !felt.type<"bn254">, !felt.type<"bn254">
      %5 = struct.readm %self[@o0] : !struct.type<@Main>, !felt.type<"bn254">
      constrain.eq %5, %3 : !felt.type<"bn254">, !felt.type<"bn254">
      %6 = struct.readm %self[@o1] : !struct.type<@Main>, !felt.type<"bn254">
      constrain.eq %6, %4 : !felt.type<"bn254">, !felt.type<"bn254">
      constrain.eq %5, %3 : !felt.type<"bn254">, !felt.type<"bn254">
      constrain.eq %6, %4 : !felt.type<"bn254">, !felt.type<"bn254">
      function.return
    }
  }
}

module attributes {llzk.lang = "quotient-lang", llzk.main = !struct.type<@Main>} {
  struct.def @Main {
    struct.member @o0 : !felt.type<"babybear"> {llzk.pub}
    struct.member @o1 : !felt.type<"babybear"> {llzk.pub}
    function.def @compute(%x0: !felt.type<"babybear"> {llzk.pub}, %x1: !felt.type<"babybear"> {llzk.pub}, %w0: !felt.type<"babybear">, %w1: !felt.type<"babybear">) -> !struct.type<@Main> {
      %self = struct.new : !struct.type<@Main>
      %0 = felt.const 11 : !felt.type<"babybear">
      %1 = felt.mul %x0, %w0 : !felt.type<"babybear">, !felt.type<"babybear">
      %2 = felt.add %1, %0 : !felt.type<"babybear">, !felt.type<"babybear">
      %3 = felt.sub %2, %x1 : !felt.type<"babybear">, !felt.type<"babybear">
      %4 = felt.mul %x1, %w1 : !felt.type<"babybear">, !felt.type<"babybear">
      struct.writem %self[@o0] = %3 : !struct.type<@Main>, !felt.type<"babybear">
      struct.writem %self[@o1] = %4 : !struct.type<@Main>, !felt.type<"babybear">
      function.return %self : !struct.type<@Main>
    }
    function.def @constrain(%self: !struct.type<@Main>, %x0: !felt.type<"babybear"> {llzk.pub}, %x1: !felt.type<"babybear"> {llzk.pub}, %w0: !felt.type<"babybear">, %w1: !felt.type<"babybear">) {
      %0 = felt.const 11 : !felt.type<"babybear">
      %1 = felt.mul %x0, %w0 : !felt.type<"babybear">, !felt.type<"babybear">
      %2 = felt.add %1, %0 : !felt.type<"babybear">, !felt.type<"babybear">
      %3 = felt.sub %2, %x1 : !felt.type<"babybear">, !felt.type<"babybear">
      %4 = felt.mul %x1, %w1 : !felt.type<"babybear">, !felt.type<"babybear">
      %5 = struct.readm %self[@o0] : !struct.type<@Main>, !felt.type<"babybear">
      constrain.eq %5, %3 : !felt.type<"babybear">, !felt.type<"babybear">
      %6 = struct.readm %self[@o1] : !struct.type<@Main>, !felt.type<"babybear">
      constrain.eq %6, %4 : !felt.type<"babybear">, !felt.type<"babybear">
      constrain.eq %5, %3 : !felt.type<"babybear">, !felt.type<"babybear">
      constrain.eq %6, %4 : !felt.type<"babybear">, !felt.type<"babybear">
      function.return
    }
  }
}

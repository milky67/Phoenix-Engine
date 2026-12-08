
        local startY = 0
        function on_start()
            entity.set_position(1, 2, 3)
            startY = 2
        end
        function on_update(dt)
            entity.translate(0, 0, dt * 10)
        end
    